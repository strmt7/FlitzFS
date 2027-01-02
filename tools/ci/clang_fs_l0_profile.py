"""First-party exact FS Linux L0 selected configuration/source roster gate.
No process, file access, configure, compiler analysis, upload or scanner claim.
The outer holder must independently bind actual CMake/compiler/material custody.
"""
from pathlib import PurePosixPath
import hashlib
import json
import re

POLICY_BYTES = 166483
POLICY_SHA = "d9230cab8b266e14527cdfff834a12f35111d67600b41ac394e8748ee86455d2"
POLICY_ROOT = "a265756fdc9d6035446ba53550ffab42da01f45c"
SOURCE_LEAF = re.compile(r"[A-Za-z0-9._+-]+(?:/[A-Za-z0-9._+-]+)*\Z")
SHA256 = re.compile(r"[0-9a-f]{64}\Z")
SHA1 = re.compile(r"[0-9a-f]{40}\Z")
TARGET = re.compile(r"[A-Za-z0-9_.+-]{1,128}\Z")
STANDALONE_AUTHORITY = (
    ("include/flitz/commerce/store_entitlement_gate.hpp", "header"),
    ("tests/commerce/CMakeLists.txt", "cmake"),
    ("tests/store_entitlement_gate_tests.cpp", "potential-TU"),
)
WORKER_TRANSPORT_HEADER_AUTHORITY = ("src/windows/fixed_carrier_worker_transport.hpp",)
AEAD_STRUCTURAL_AUTHORITY = (
    ("include/flitz/research/aead_envelope_preflight.hpp", "header"),
    ("tests/aead/CMakeLists.txt", "cmake"),
    ("tests/aead_envelope_preflight_tests.cpp", "potential-TU"),
)
BRIDGE_HEADER_AUTHORITY = ("src/windows/fixed_carrier_bridge.hpp",)
H10_STAGE_A_AUTHORITY = (
    ("tests/h10/CMakeLists.txt", "cmake"),
    ("tests/h10_transfer_stage_a.hpp", "header"),
    ("tests/h10_transfer_stage_a_fixture.cpp", "potential-TU"),
)
H10_STAGE_B1_AUTHORITY = (
    ("src/windows/fixed_carrier_output_transfer.hpp", "header"),
    ("tests/h10_transfer_output_stage_b1.hpp", "header"),
    ("tests/h10_transfer_output_stage_b1_fixture.cpp", "potential-TU"),
    ("tests/h10b/CMakeLists.txt", "cmake"),
)
H10_STAGE_B2_AUTHORITY = (
    ("tests/h10_transfer_stage_b2_backing.hpp", "header"),
    ("tests/h10_transfer_stage_b2_fixture.cpp", "potential-TU"),
    ("tests/h10_transfer_stage_b2_trace.hpp", "header"),
    ("tests/h10_transfer_stage_b2_trace_controls.hpp", "header"),
    ("tests/h10_transfer_stage_b2_transport.hpp", "header"),
    ("tests/h10b2/CMakeLists.txt", "cmake"),
)
H10_STAGE_C1_AUTHORITY = (
    ("src/windows/fixed_carrier_controller_observer.hpp", "header"),
    ("tests/h10_transfer_stage_c1_controls.hpp", "header"),
    ("tests/h10_transfer_stage_c1_transport.hpp", "header"),
    ("tests/h10c1/CMakeLists.txt", "cmake"),
)
H10_STAGE_C2_AUTHORITY = (("tests/h10c2/CMakeLists.txt", "cmake"),)
H10_STAGE_C3_AUTHORITY = (("tests/h10c3/CMakeLists.txt", "cmake"),)
H10_STAGE_C4B_AUTHORITY = (
    ("tests/h10_c4_durable_receipt.hpp", "header"),
    ("tests/h10_c4b_journal_transport.hpp", "header"),
    ("tests/h10_c4b_native_journal.hpp", "header"),
    ("tests/h10c4b/CMakeLists.txt", "cmake"),
    ("tests/hosted_h10_c4_durable_receipt_controls.cpp", "potential-TU"),
    ("tests/hosted_h10_c4b_native_journal.cpp", "potential-TU"),
)
H10_STAGE_C4C_AUTHORITY = (
    ("tests/h10_c4c_controller_side.hpp", "header"),
    ("tests/h10_c4c_controller_transport.hpp", "header"),
    ("tests/h10_c4c_final_cold.hpp", "header"),
    ("tests/h10_c4c_initial_cold.hpp", "header"),
    ("tests/h10_c4c_journal_process.hpp", "header"),
    ("tests/h10_c4c_journal_roles.hpp", "header"),
    ("tests/h10_c4c_journal_transport.hpp", "header"),
    ("tests/h10_c4c_mounted_journal.hpp", "header"),
    ("tests/h10c4c/CMakeLists.txt", "cmake"),
)

H10_STAGE_C4D_AUTHORITY = (
    ("tests/h10_c4d_native_protected_witness.hpp", "header"),
    ("tests/h10_c4d_native_witness_scenario.hpp", "header"),
    ("tests/h10_c4d_protected_witness_transport.hpp", "header"),
    ("tests/h10_c4d_witness_model.hpp", "header"),
    ("tests/h10c4d/CMakeLists.txt", "cmake"),
    ("tests/hosted_h10_c4d_native_protected_witness.cpp", "potential-TU"),
    ("tests/hosted_h10_c4d_witness_model_controls.cpp", "potential-TU"),
)
H10_STAGE_C4E_A1_AUTHORITY = (
    ("tests/h10_c4e_anchor_model.hpp", "header"),
    ("tests/hosted_h10_c4e_anchor_model_controls.cpp", "potential-TU"),
)
H10_STAGE_C4E_B1_AUTHORITY = (
    ("tests/h10_c4e_anchor_transport.hpp", "header"),
    ("tests/h10_c4e_native_anchor.hpp", "header"),
    ("tests/h10_c4e_native_anchor_scenario.hpp", "header"),
    ("tests/h10c4e/CMakeLists.txt", "cmake"),
    ("tests/hosted_h10_c4e_native_anchor.cpp", "potential-TU"),
)

CFAPI_P1_AUTHORITY = (
    ("src/cfapi_projection_source.cpp", "potential-TU"),
    ("src/cfapi_projection_source.hpp", "header"),
    ("tests/test_cfapi_projection_source.cpp", "potential-TU"),
)


CLEAN_GENERATION_AUTHORITY = (
    ("src/clean_generation.hpp", "header"),
    ("src/framed_prefix_block_research.hpp", "header"),
    ("tests/clean_generation/CMakeLists.txt", "cmake"),
    ("tests/test_clean_generation.cpp", "potential-TU"),
    ("tests/test_framed_prefix_block_research.cpp", "potential-TU"),
)

CLEAN_RECOVERY_AUTHORITY = (
    ("src/clean_generation_recovery.hpp", "header"),
    ("tests/test_clean_generation_recovery.cpp", "potential-TU"),
)
CLEAN_CFAPI_RANGE_AUTHORITY = (
    ("src/clean_cfapi_range_plan.hpp", "header"),
    ("tests/test_clean_cfapi_range_plan.cpp", "potential-TU"),
)
CLEAN_V22_AUTHORITY = CLEAN_RECOVERY_AUTHORITY + CLEAN_CFAPI_RANGE_AUTHORITY


def clean_v22_authority(static):
    config = static["configuration"]
    recovery = tuple(tuple(row) for row in config.get("clean_recovery_additions", []))
    planner = tuple(tuple(row) for row in config.get("clean_cfapi_range_additions", []))
    present = ("clean_recovery_additions" in config, "clean_cfapi_range_additions" in config)
    need((present == (False, False) and recovery == planner == ()) or
         (present == (True, True) and recovery == CLEAN_RECOVERY_AUTHORITY and
          planner == CLEAN_CFAPI_RANGE_AUTHORITY),
         "exact paired clean recovery and range source authority")
    return recovery + planner


CLEAN_COLD_REOPEN_AUTHORITY = (
    ("src/clean_cold_reopen.hpp", "header"),
    ("src/clean_logical_digest.hpp", "header"),
    ("tests/test_clean_cold_reopen.cpp", "potential-TU"),
)
CLEAN_COLD_TICKET_AUTHORITY = (
    ("src/clean_cold_ticket.hpp", "header"),
    ("tests/test_clean_cold_ticket.cpp", "potential-TU"),
)
CLEAN_V23_AUTHORITY = CLEAN_COLD_REOPEN_AUTHORITY + CLEAN_COLD_TICKET_AUTHORITY


def clean_v23_authority(static):
    config = static["configuration"]
    cold = tuple(tuple(row) for row in config.get("clean_cold_reopen_additions", []))
    ticket = tuple(tuple(row) for row in config.get("clean_cold_ticket_additions", []))
    present = ("clean_cold_reopen_additions" in config, "clean_cold_ticket_additions" in config)
    need((present == (False, False) and cold == ticket == ()) or
         (present == (True, True) and cold == CLEAN_COLD_REOPEN_AUTHORITY and ticket == CLEAN_COLD_TICKET_AUTHORITY),
         "exact paired clean cold reopen and ticket source authority")
    return cold + ticket


CLEAN_NATIVE_TRANSPORT_AUTHORITY = (
    ("src/cfapi_standalone_transport.cpp", "potential-TU"),
    ("src/cfapi_standalone_transport.hpp", "header"),
    ("tests/test_cfapi_standalone_held_body.cpp", "potential-TU"),
    ("tests/test_cfapi_standalone_read.cpp", "potential-TU"),
    ("tests/test_cfapi_standalone_writeback.cpp", "potential-TU"),
)
CLEAN_NATIVE_VAULT_AUTHORITY = (
    ("src/clean_native_vault_transaction.cpp", "potential-TU"),
    ("src/clean_native_vault_transaction.hpp", "header"),
    ("tests/test_clean_native_vault_transaction.cpp", "potential-TU"),
)
CLEAN_CFAPI_REQUEST_LEDGER_AUTHORITY = (
    ("src/clean_cfapi_request_ledger.hpp", "header"),
    ("tests/test_clean_cfapi_request_ledger.cpp", "potential-TU"),
)
CLEAN_V24_AUTHORITY = CLEAN_NATIVE_TRANSPORT_AUTHORITY + CLEAN_NATIVE_VAULT_AUTHORITY + CLEAN_CFAPI_REQUEST_LEDGER_AUTHORITY


def clean_v24_authority(static):
    config = static["configuration"]
    transport = tuple(tuple(row) for row in config.get("clean_native_transport_additions", []))
    vault = tuple(tuple(row) for row in config.get("clean_native_vault_additions", []))
    ledger = tuple(tuple(row) for row in config.get("clean_cfapi_request_ledger_additions", []))
    present = ("clean_native_transport_additions" in config, "clean_native_vault_additions" in config,
               "clean_cfapi_request_ledger_additions" in config)
    need((present == (False, False, False) and transport == vault == ledger == ()) or
         (present == (True, True, True) and transport == CLEAN_NATIVE_TRANSPORT_AUTHORITY
          and vault == CLEAN_NATIVE_VAULT_AUTHORITY and ledger == CLEAN_CFAPI_REQUEST_LEDGER_AUTHORITY),
         "exact combined clean native transport, vault and request ledger source authority")
    return transport + vault + ledger


STORE_FEATURE_POLICY_AUTHORITY = (
    ("include/flitz/commerce/store_feature_policy.hpp", "header"),
    ("tests/store_feature_policy_tests.cpp", "potential-TU"),
)


def store_feature_policy_authority(static):
    config = static["configuration"]
    feature = tuple(tuple(row) for row in config.get("store_feature_policy_additions", []))
    present = "store_feature_policy_additions" in config
    need((not present and feature == ()) or (present and feature == STORE_FEATURE_POLICY_AUTHORITY),
         "exact independent Store feature policy source authority")
    return feature


CLEAN_CFAPI_EMIT_AUTHORITY = (
    ("src/clean_cfapi_emit.hpp", "header"),
    ("tests/test_clean_cfapi_emit.cpp", "potential-TU"),
)


def clean_cfapi_emit_authority(static):
    config = static["configuration"]
    emit = tuple(tuple(row) for row in config.get("clean_cfapi_emit_additions", []))
    present = "clean_cfapi_emit_additions" in config
    need((not present and emit == ()) or (present and emit == CLEAN_CFAPI_EMIT_AUTHORITY),
         "exact independent clean CFAPI emit source authority")
    return emit


CLEAN_PERSISTENT_VAULT_AUTHORITY = (
    ("src/clean_persistent_vault_authority.hpp", "header"),
    ("tests/test_clean_persistent_vault_authority.cpp", "potential-TU"),
)


def clean_persistent_vault_authority(static):
    config = static["configuration"]
    vault = tuple(tuple(row) for row in config.get("clean_persistent_vault_authority_additions", []))
    present = "clean_persistent_vault_authority_additions" in config
    need((not present and vault == ()) or (present and vault == CLEAN_PERSISTENT_VAULT_AUTHORITY),
         "exact independent clean persistent vault source authority")
    return vault


CLEAN_NATIVE_COLD_INGEST_AUTHORITY = (
    ("src/clean_native_cold_process.cpp", "potential-TU"),
    ("src/clean_native_cold_process.hpp", "header"),
    ("src/clean_ordinary_ingest.cpp", "potential-TU"),
    ("src/clean_ordinary_ingest.hpp", "header"),
    ("tests/test_cfapi_clean_ordinary_ingest.cpp", "potential-TU"),
    ("tests/test_clean_native_cold_process.cpp", "potential-TU"),
)

CLEAN_CFAPI_EMIT_CLAIM_BRIDGE_AUTHORITY = (
    ("src/clean_cfapi_emit_claim_bridge.hpp", "header"),
    ("tests/test_clean_cfapi_emit_claim_bridge.cpp", "potential-TU"),
)

CLEAN_NATIVE_BRIDGE_AUTHORITY = CLEAN_NATIVE_COLD_INGEST_AUTHORITY + CLEAN_CFAPI_EMIT_CLAIM_BRIDGE_AUTHORITY


def clean_native_bridge_authority(static):
    config = static["configuration"]
    cold_key, bridge_key = "clean_native_cold_ingest_additions", "clean_cfapi_emit_claim_bridge_additions"
    cold = tuple(tuple(row) for row in config.get(cold_key, []))
    bridge = tuple(tuple(row) for row in config.get(bridge_key, []))
    present = (cold_key in config, bridge_key in config)
    need((present == (False, False) and cold == bridge == ()) or
         (present == (True, True) and cold == CLEAN_NATIVE_COLD_INGEST_AUTHORITY
          and bridge == CLEAN_CFAPI_EMIT_CLAIM_BRIDGE_AUTHORITY),
         "exact paired clean native continuation and emit claim bridge source authority")
    return cold + bridge


# Exact combined independent capacity and already measured native fixtures.
CLEAN_LOCAL_CAPACITY_AUTHORITY = (
    ("src/clean_local_capacity.hpp", "header"),
    ("tests/test_clean_local_capacity.cpp", "potential-TU"),
)
CLEAN_NATIVE_PERSISTENT_VAULT_AUTHORITY = (
    ("src/clean_native_persistent_vault.cpp", "potential-TU"),
    ("src/clean_native_persistent_vault.hpp", "header"),
    ("tests/test_clean_native_persistent_vault.cpp", "potential-TU"),
)
CLEAN_NATIVE_WRITEBACK_METADATA_AUTHORITY = (
    ("tests/test_cfapi_standalone_writeback_metadata.cpp", "potential-TU"),
)
CLEAN_V29_AUTHORITY = (CLEAN_LOCAL_CAPACITY_AUTHORITY + CLEAN_NATIVE_PERSISTENT_VAULT_AUTHORITY
                       + CLEAN_NATIVE_WRITEBACK_METADATA_AUTHORITY)


def clean_v29_authority(static):
    config = static["configuration"]
    keys = ("clean_local_capacity_additions", "clean_native_persistent_vault_additions",
            "clean_native_writeback_metadata_additions")
    groups = tuple(tuple(tuple(row) for row in config.get(key, [])) for key in keys)
    present = tuple(key in config for key in keys)
    need((present == (False, False, False) and groups == ((), (), ())) or
         (present == (True, True, True) and groups == (CLEAN_LOCAL_CAPACITY_AUTHORITY,
          CLEAN_NATIVE_PERSISTENT_VAULT_AUTHORITY, CLEAN_NATIVE_WRITEBACK_METADATA_AUTHORITY)),
         "exact combined clean local capacity and measured native persistent metadata source authority")
    return groups[0] + groups[1] + groups[2]


# Exact independent dirty-writeback journal research source authority.
CLEAN_DIRTY_WRITEBACK_JOURNAL_AUTHORITY = (
    ("src/clean_dirty_writeback_journal.hpp", "header"),
    ("tests/test_clean_dirty_writeback_journal.cpp", "potential-TU"),
)


def clean_v30_authority(static):
    config = static["configuration"]
    journal = tuple(tuple(row) for row in config.get("clean_dirty_writeback_journal_additions", []))
    present = "clean_dirty_writeback_journal_additions" in config
    need((not present and journal == ()) or (present and journal == CLEAN_DIRTY_WRITEBACK_JOURNAL_AUTHORITY),
         "exact independent dirty writeback journal source authority")
    return journal


# Exact independent clean product seed material authority.
CLEAN_PRODUCT_SEED_AUTHORITY = (
    ("clean_product/CMakeLists.txt", "cmake"),
    ("src/clean_file_core.cpp", "potential-TU"),
    ("src/clean_file_core.hpp", "header"),
    ("src/clean_file_dev_linux.cpp", "potential-TU"),
    ("tests/test_clean_file_core.cpp", "potential-TU"),
)


def clean_v31_authority(static):
    config = static["configuration"]
    product = tuple(tuple(row) for row in config.get("clean_product_seed_additions", []))
    present = "clean_product_seed_additions" in config
    need((not present and product == ()) or (present and product == CLEAN_PRODUCT_SEED_AUTHORITY),
         "exact independent clean product seed source authority")
    return product


# Exact independent bounded compression research material authority.
CLEAN_BOUNDED_COMPRESSION_RESEARCH_AUTHORITY = (
    ("src/clean_pair_residual_research.hpp", "header"),
    ("src/clean_shift_edit_envelope.hpp", "header"),
    ("src/clean_shift_edit_research.hpp", "header"),
    ("tests/clean_shift_edit_research_oracle.hpp", "header"),
    ("tests/test_clean_pair_residual_research.cpp", "potential-TU"),
    ("tests/test_clean_shift_edit_envelope.cpp", "potential-TU"),
    ("tests/test_clean_shift_edit_research.cpp", "potential-TU"),
)


def clean_v32_authority(static):
    config = static["configuration"]
    research = tuple(tuple(row) for row in config.get("clean_bounded_compression_research_additions", []))
    present = "clean_bounded_compression_research_additions" in config
    need((not present and research == ()) or (present and research == CLEAN_BOUNDED_COMPRESSION_RESEARCH_AUTHORITY),
         "exact independent bounded compression research source authority")
    return research


# Exact independent committed read-only snapshot material authority.
CLEAN_COMMITTED_READONLY_SNAPSHOT_AUTHORITY = (
    ("src/clean_committed_readonly_snapshot.hpp", "header"),
    ("tests/test_clean_committed_readonly_snapshot.cpp", "potential-TU"),
)


def clean_v33_authority(static):
    config = static["configuration"]
    snapshot = tuple(tuple(row) for row in config.get("clean_committed_readonly_snapshot_additions", []))
    present = "clean_committed_readonly_snapshot_additions" in config
    need((not present and snapshot == ()) or (present and snapshot == CLEAN_COMMITTED_READONLY_SNAPSHOT_AUTHORITY),
         "exact independent committed read-only snapshot source authority")
    return snapshot


# Exact independent native snapshot regression material authority.
CLEAN_NATIVE_SNAPSHOT_REGRESSION_AUTHORITY = (
    ("src/clean_native_committed_snapshot.hpp", "header"),
    ("src/clean_snapshot_journal_token.hpp", "header"),
)


def clean_v34_authority(static):
    config = static["configuration"]
    snapshot = tuple(tuple(row) for row in config.get("clean_native_snapshot_regression_additions", []))
    present = "clean_native_snapshot_regression_additions" in config
    need((not present and snapshot == ()) or (present and snapshot == CLEAN_NATIVE_SNAPSHOT_REGRESSION_AUTHORITY),
         "exact independent native snapshot regression source authority")
    return snapshot


# Exact independent portable native cancel model material authority.
CLEAN_NATIVE_CANCEL_MODEL_AUTHORITY = (
    ("src/clean_native_cancel_model.hpp", "header"),
    ("tests/test_clean_native_cancel_model.cpp", "potential-TU"),
)


def clean_v35_authority(static):
    config = static["configuration"]
    snapshot = tuple(tuple(row) for row in config.get("clean_native_cancel_model_additions", []))
    present = "clean_native_cancel_model_additions" in config
    need((not present and snapshot == ()) or (present and snapshot == CLEAN_NATIVE_CANCEL_MODEL_AUTHORITY),
         "exact independent portable native cancel model source authority")
    return snapshot


# Exact independent native snapshot combined source authority.
CLEAN_NATIVE_SNAPSHOT_COMBINED_AUTHORITY = (
    ("tests/test_clean_native_committed_snapshot.cpp", "potential-TU"),
    ("tests/test_clean_native_snapshot_journal_producer.cpp", "potential-TU"),
)


def clean_v36_authority(static):
    config = static["configuration"]
    snapshot = tuple(tuple(row) for row in config.get("clean_native_snapshot_combined_additions", []))
    present = "clean_native_snapshot_combined_additions" in config
    need((not present and snapshot == ()) or (present and snapshot == CLEAN_NATIVE_SNAPSHOT_COMBINED_AUTHORITY),
         "exact independent native snapshot combined source authority")
    return snapshot




# Exact independent Store provider owner source authority.
CLEAN_STORE_PROVIDER_OWNER_AUTHORITY = (
    ("include/flitz/commerce/store_provider_owner_model.hpp", "header"),
    ("tests/store_provider_owner_model_tests.cpp", "potential-TU"),
)


def clean_v37_authority(static):
    config = static["configuration"]
    snapshot = tuple(tuple(row) for row in config.get("clean_store_provider_owner_additions", []))
    present = "clean_store_provider_owner_additions" in config
    need((not present and snapshot == ()) or (present and snapshot == CLEAN_STORE_PROVIDER_OWNER_AUTHORITY),
         "exact independent Store provider owner source authority")
    return snapshot


# Exact independent native caller token metadata source authority.
CLEAN_NATIVE_CALLER_TOKEN_METADATA_AUTHORITY = (
    ("tests/test_cfapi_caller_token_metadata.cpp", "potential-TU"),
)


def clean_v38_authority(static):
    config = static["configuration"]
    snapshot = tuple(tuple(row) for row in config.get("clean_native_caller_token_metadata_additions", []))
    present = "clean_native_caller_token_metadata_additions" in config
    need((not present and snapshot == ()) or (present and snapshot == CLEAN_NATIVE_CALLER_TOKEN_METADATA_AUTHORITY),
         "exact independent native caller token metadata source authority")
    return snapshot


# Exact independent clean Windows product CLI source authority, default root graph unchanged.
CLEAN_PRODUCT_WINDOWS_CLI_AUTHORITY = (
    ("clean_product/windows_file_cli.cpp", "potential-TU"),
)


def clean_v39_authority(static):
    config = static["configuration"]
    snapshot = tuple(tuple(row) for row in config.get("clean_product_windows_cli_additions", []))
    present = "clean_product_windows_cli_additions" in config
    need((not present and snapshot == ()) or (present and snapshot == CLEAN_PRODUCT_WINDOWS_CLI_AUTHORITY),
         "exact independent clean Windows product CLI source authority")
    return snapshot


# Exact original native cancellation fixture source authority; no default/wider graph.
CLEAN_NATIVE_CANCEL_FIXTURE_AUTHORITY = (
    ("src/clean_native_cancel_fixture_protocol.hpp", "header"),
    ("src/clean_native_cancel_fixture_win32.hpp", "header"),
    ("tests/test_clean_native_cancel_fixture_protocol.cpp", "potential-TU"),
    ("tests/test_clean_native_cancel_fixture_win32.cpp", "potential-TU"),
)


def clean_v40_authority(static):
    config = static["configuration"]
    snapshot = tuple(tuple(row) for row in config.get("clean_native_cancel_fixture_additions", []))
    present = "clean_native_cancel_fixture_additions" in config
    need((not present and snapshot == ()) or (present and snapshot == CLEAN_NATIVE_CANCEL_FIXTURE_AUTHORITY),
         "exact independent native cancellation fixture source authority")
    return snapshot


# Exact original P1 runtime ownership and directory roster models; standalone optional source only.
CLEAN_PRODUCT_P1_RUNTIME_MODELS_AUTHORITY = (
    ("clean_product/directory_roster_model.hpp", "header"),
    ("clean_product/directory_roster_model_tests.cpp", "potential-TU"),
    ("clean_product/p1_fixed18_owner_model.hpp", "header"),
    ("clean_product/p1_fixed18_owner_model_tests.cpp", "potential-TU"),
)


def clean_v41_authority(static):
    config = static["configuration"]
    snapshot = tuple(tuple(row) for row in config.get("clean_product_p1_runtime_models_additions", []))
    present = "clean_product_p1_runtime_models_additions" in config
    need((not present and snapshot == ()) or (present and snapshot == CLEAN_PRODUCT_P1_RUNTIME_MODELS_AUTHORITY),
         "exact independent P1 runtime model source authority")
    return snapshot


# Exact original synchronized common CPU block V1 standalone source; no product/default integration.
CLEAN_COMMON_CPU_BLOCK_AUTHORITY = (
    ("research/common_cpu_block/CMakeLists.txt", "cmake"),
    ("research/common_cpu_block/block_codec_v1.cpp", "potential-TU"),
    ("research/common_cpu_block/block_codec_v1.hpp", "header"),
    ("research/common_cpu_block/block_codec_v1_fast_nomatch.hpp", "header"),
    ("research/common_cpu_block/block_codec_v1_fast_nomatch_tests.cpp", "potential-TU"),
    ("research/common_cpu_block/block_codec_v1_public_consumer.cpp", "potential-TU"),
    ("research/common_cpu_block/block_codec_v1_test_fixtures.hpp", "header"),
    ("research/common_cpu_block/block_codec_v1_tests.cpp", "potential-TU"),
    ("research/common_cpu_block/block_codec_v1_wire.hpp", "header"),
    ("research/decimal_lane/adaptive_context/adaptive_context_frame.hpp", "header"),
    ("research/decimal_lane/adaptive_context/adaptive_context_oracle.hpp", "header"),
    ("research/decimal_lane/adaptive_context/adaptive_context_reference.hpp", "header"),
    ("research/decimal_lane/adaptive_context/phrase_dependency_profile.hpp", "header"),
    ("research/decimal_lane/context_rank/context_rank_frame.hpp", "header"),
    ("research/decimal_lane/context_rank/context_rank_frame_oracle.hpp", "header"),
    ("research/decimal_lane/context_rank/context_rank_oracle.hpp", "header"),
    ("research/decimal_lane/context_rank/context_rank_reference.hpp", "header"),
    ("research/decimal_lane/context_rank/cr_jl_oracle.hpp", "header"),
    ("research/decimal_lane/context_rank/cr_jl_reference.hpp", "header"),
    ("research/decimal_lane/context_rank/cr_jl_types.hpp", "header"),
    ("research/decimal_lane/context_rank/cr_joint_literal_frame.hpp", "header"),
    ("research/decimal_lane/context_rank/cr_joint_literal_frame_oracle.hpp", "header"),
    ("research/decimal_lane/context_rank/cr_joint_residual_frame.hpp", "header"),
    ("research/decimal_lane/context_rank/cr_joint_residual_frame_oracle.hpp", "header"),
    ("research/decimal_lane/context_rank/cr_joint_residual_oracle.hpp", "header"),
    ("research/decimal_lane/context_rank/cr_joint_residual_reference.hpp", "header"),
    ("research/decimal_lane/context_rank/cr_joint_schedule_frame.hpp", "header"),
    ("research/decimal_lane/context_rank/cr_joint_schedule_frame_oracle.hpp", "header"),
    ("research/decimal_lane/context_rank/cr_joint_schedule_oracle.hpp", "header"),
    ("research/decimal_lane/context_rank/cr_joint_schedule_reference.hpp", "header"),
    ("research/decimal_lane/context_rank/cr_joint_tail_frame.hpp", "header"),
    ("research/decimal_lane/context_rank/cr_joint_tail_frame_oracle.hpp", "header"),
    ("research/decimal_lane/context_rank/cr_jt_oracle.hpp", "header"),
    ("research/decimal_lane/context_rank/cr_jt_reference.hpp", "header"),
    ("research/decimal_lane/context_rank/cr_jt_types.hpp", "header"),
    ("research/private_app_cpu/owned_clean_phrase/owned_phrase_primitives.hpp", "header"),
    ("research/private_app_cpu/owned_clean_phrase/owned_v2_sha256.hpp", "header"),
    ("research/private_app_cpu/owned_clean_phrase/owned_wire_primitives.hpp", "header"),
)


def clean_v42_authority(static):
    config = static["configuration"]
    snapshot = tuple(tuple(row) for row in config.get("clean_common_cpu_block_additions", []))
    present = "clean_common_cpu_block_additions" in config
    need((not present and snapshot == ()) or (present and snapshot == CLEAN_COMMON_CPU_BLOCK_AUTHORITY),
         "exact independent common CPU block source authority")
    return snapshot


# Exact original optional fixed16 page grouping source; no product/default integration.
CLEAN_FS_FIXED16_GROUPING_AUTHORITY = (
    ("research/fs_page_grouping/CMakeLists.txt", "cmake"),
    ("research/fs_page_grouping/fixed16_grouping_r0.hpp", "header"),
    ("research/fs_page_grouping/fixed16_grouping_r0_tests.cpp", "potential-TU"),
)


def clean_v43_authority(static):
    config = static["configuration"]
    snapshot = tuple(tuple(row) for row in config.get("clean_fs_fixed16_grouping_additions", []))
    present = "clean_fs_fixed16_grouping_additions" in config
    need((not present and snapshot == ()) or (present and snapshot == CLEAN_FS_FIXED16_GROUPING_AUTHORITY),
         "exact independent FS fixed16 grouping source authority")
    return snapshot


# Exact original test-only READY/GO source; no product/default integration.
CLEAN_PRODUCT_P1_READY_GO_TEST_AUTHORITY = (
    ("clean_product/p1_ready_go_fixture_paths.hpp", "header"),
    ("clean_product/p1_ready_go_fixture_paths_tests.cpp", "potential-TU"),
    ("clean_product/p1_ready_go_native_token.hpp", "header"),
    ("clean_product/windows_file_cli_ready_go_test.cpp", "potential-TU"),
)


def clean_v44_authority(static):
    config = static["configuration"]
    snapshot = tuple(tuple(row) for row in config.get("clean_product_p1_ready_go_test_additions", []))
    present = "clean_product_p1_ready_go_test_additions" in config
    need((not present and snapshot == ()) or (present and snapshot == CLEAN_PRODUCT_P1_READY_GO_TEST_AUTHORITY),
         "exact independent P1 READY/GO test-only source authority")
    return snapshot


# Exact original parent/capture compile-only source; no product/default integration.
CLEAN_PRODUCT_P1_PARENT_CAPTURE_COMPILE_AUTHORITY = (
    ("clean_product/p1_ready_go_capture_lifecycle.hpp", "header"),
    ("clean_product/p1_ready_go_capture_lifecycle_tests.cpp", "potential-TU"),
    ("clean_product/p1_ready_go_capture_pipe_shape.hpp", "header"),
    ("clean_product/p1_ready_go_capture_pipe_shape_tests.cpp", "potential-TU"),
    ("clean_product/p1_ready_go_parent_contract.hpp", "header"),
    ("clean_product/p1_ready_go_parent_contract_tests.cpp", "potential-TU"),
    ("clean_product/p1_ready_go_parent_native_capture.hpp", "header"),
    ("clean_product/p1_ready_go_parent_native_capture_compile_only.cpp", "potential-TU"),
    ("clean_product/p1_ready_go_parent_native_launch.hpp", "header"),
    ("clean_product/p1_ready_go_parent_native_launch_compile_only.cpp", "potential-TU"),
)


def clean_v45_authority(static):
    config = static["configuration"]
    snapshot = tuple(tuple(row) for row in config.get("clean_product_p1_parent_capture_compile_additions", []))
    present = "clean_product_p1_parent_capture_compile_additions" in config
    need((not present and snapshot == ()) or (present and snapshot == CLEAN_PRODUCT_P1_PARENT_CAPTURE_COMPILE_AUTHORITY),
         "exact independent P1 parent/capture compile-only source authority")
    return snapshot


# Exact original clean file UI fixture source; no product/default integration.
CLEAN_PRODUCT_P1_CLEAN_FILE_UI_FIXTURE_AUTHORITY = (
    ("clean_product/p1_clean_file_ui_presenter.hpp", "header"),
    ("clean_product/p1_clean_file_ui_presenter_tests.cpp", "potential-TU"),
)


def clean_v46_authority(static):
    config = static["configuration"]
    snapshot = tuple(tuple(row) for row in config.get("clean_product_p1_clean_file_ui_fixture_additions", []))
    present = "clean_product_p1_clean_file_ui_fixture_additions" in config
    need((not present and snapshot == ()) or (present and snapshot == CLEAN_PRODUCT_P1_CLEAN_FILE_UI_FIXTURE_AUTHORITY),
         "exact independent P1 clean file UI fixture source authority")
    return snapshot


# Exact original clean file UI receipt bridge source; no product/default integration.
CLEAN_PRODUCT_P1_CLEAN_FILE_UI_RECEIPT_BRIDGE_AUTHORITY = (
    ("clean_product/p1_clean_file_ui_cli_receipt.hpp", "header"),
    ("clean_product/p1_clean_file_ui_cli_receipt_tests.cpp", "potential-TU"),
)


def clean_v47_authority(static):
    config = static["configuration"]
    snapshot = tuple(tuple(row) for row in config.get("clean_product_p1_clean_file_ui_receipt_bridge_additions", []))
    present = "clean_product_p1_clean_file_ui_receipt_bridge_additions" in config
    need((not present and snapshot == ()) or (present and snapshot == CLEAN_PRODUCT_P1_CLEAN_FILE_UI_RECEIPT_BRIDGE_AUTHORITY),
         "exact independent P1 clean file UI receipt bridge source authority")
    return snapshot


# Exact original fixed16 COW reuse source; no product/default integration.
CLEAN_FS_FIXED16_COW_REUSE_AUTHORITY = (
    ("research/fs_page_grouping/fixed16_cow_reuse_r0.hpp", "header"),
    ("research/fs_page_grouping/fixed16_cow_reuse_r0_tests.cpp", "potential-TU"),
)


def clean_v48_authority(static):
    config = static["configuration"]
    snapshot = tuple(tuple(row) for row in config.get("clean_fs_fixed16_cow_reuse_additions", []))
    present = "clean_fs_fixed16_cow_reuse_additions" in config
    need((not present and snapshot == ()) or (present and snapshot == CLEAN_FS_FIXED16_COW_REUSE_AUTHORITY),
         "exact independent fixed16 COW reuse source authority")
    return snapshot


# Exact original P1 borrow-aware known-no-child source; no product/default integration.
CLEAN_PRODUCT_P1_BORROW_NO_CHILD_AUTHORITY = (
    ("clean_product/p1_ready_go_borrow_aware_parent_owners.hpp", "header"),
    ("clean_product/p1_ready_go_borrow_aware_parent_owners_tests.cpp", "potential-TU"),
    ("clean_product/p1_ready_go_capture_owner_join.hpp", "header"),
    ("clean_product/p1_ready_go_capture_owner_join_tests.cpp", "potential-TU"),
    ("clean_product/p1_ready_go_native_borrow_no_child_controller.hpp", "header"),
    ("clean_product/p1_ready_go_native_borrow_no_child_controller_compile_only.cpp", "potential-TU"),
    ("clean_product/p1_ready_go_native_borrow_parent_preparation.hpp", "header"),
    ("clean_product/p1_ready_go_no_child_retirement.hpp", "header"),
    ("clean_product/p1_ready_go_no_child_retirement_tests.cpp", "potential-TU"),
)


def clean_v49_authority(static):
    config = static["configuration"]
    snapshot = tuple(tuple(row) for row in config.get("clean_product_p1_borrow_no_child_additions", []))
    present = "clean_product_p1_borrow_no_child_additions" in config
    need((not present and snapshot == ()) or (present and snapshot == CLEAN_PRODUCT_P1_BORROW_NO_CHILD_AUTHORITY),
         "exact independent P1 borrow-aware no-child source authority")
    return snapshot


# Exact original P1 independent file-confirmation source; no product/default integration.
CLEAN_PRODUCT_P1_FILE_CONFIRMATION_AUTHORITY = (
    ("clean_product/p1_clean_file_ui_independent_confirmation.hpp", "header"),
    ("clean_product/p1_clean_file_ui_independent_confirmation_tests.cpp", "potential-TU"),
)


def clean_v50_authority(static):
    config = static["configuration"]
    snapshot = tuple(tuple(row) for row in config.get("clean_product_p1_file_confirmation_additions", []))
    present = "clean_product_p1_file_confirmation_additions" in config
    need((not present and snapshot == ()) or (present and snapshot == CLEAN_PRODUCT_P1_FILE_CONFIRMATION_AUTHORITY),
         "exact independent P1 file confirmation source authority")
    return snapshot


# Exact two original portable fake publication fixtures; no native or default integration.
CLEAN_PRODUCT_P1_FAKE_PUBLICATION_MODELS_AUTHORITY = (
    ("clean_product/p1_clean_file_ui_fake_native_confirmation.hpp", "header"),
    ("clean_product/p1_clean_file_ui_fake_native_confirmation_tests.cpp", "potential-TU"),
    ("clean_product/restore_publication_r0.hpp", "header"),
    ("clean_product/restore_publication_r0_tests.cpp", "potential-TU"),
)


def clean_v51_authority(static):
    config = static["configuration"]
    snapshot = tuple(tuple(row) for row in config.get("clean_product_p1_fake_publication_models_additions", []))
    present = "clean_product_p1_fake_publication_models_additions" in config
    need((not present and snapshot == ()) or (present and snapshot == CLEAN_PRODUCT_P1_FAKE_PUBLICATION_MODELS_AUTHORITY),
         "exact independent P1 fake publication models source authority")
    return snapshot


# Exact original P1 CFAPI local projection source-only compile fixture; no product/default integration.
CLEAN_PRODUCT_P1_CFAPI_LOCAL_PROJECTION_R0_AUTHORITY = (
    ("clean_product/p1_cfapi_local_projection_r0_callback.hpp", "header"),
    ("clean_product/p1_cfapi_local_projection_r0_compile_only.cpp", "potential-TU"),
    ("clean_product/p1_cfapi_local_projection_r0_fixture.hpp", "header"),
    ("clean_product/p1_cfapi_local_projection_r0_owners.hpp", "header"),
)


def clean_v52_authority(static):
    config = static["configuration"]
    snapshot = tuple(tuple(row) for row in config.get("clean_product_p1_cfapi_local_projection_r0_additions", []))
    present = "clean_product_p1_cfapi_local_projection_r0_additions" in config
    need((not present and snapshot == ()) or (present and snapshot == CLEAN_PRODUCT_P1_CFAPI_LOCAL_PROJECTION_R0_AUTHORITY),
         "exact independent P1 CFAPI local projection source authority")
    return snapshot


# Exact combined standalone record-lane and Store entitlement adapter source authority.
CLEAN_COMMON_CPU_PAID_RECORD_LANE_V1_AUTHORITY = (
    ("research/common_cpu_block/owned_paid_record_lane_v1.cpp", "potential-TU"),
    ("research/common_cpu_block/owned_paid_record_lane_v1.hpp", "header"),
    ("research/common_cpu_block/test_owned_paid_record_lane_v1.cpp", "potential-TU"),
)
CLEAN_STORE_ENTITLEMENT_ADAPTER_R0_AUTHORITY = (
    ("include/flitz/commerce/store_entitlement_adapter_r0.hpp", "header"),
    ("tests/store_entitlement_adapter_r0_tests.cpp", "potential-TU"),
)
CLEAN_V53_AUTHORITY = (CLEAN_COMMON_CPU_PAID_RECORD_LANE_V1_AUTHORITY
                       + CLEAN_STORE_ENTITLEMENT_ADAPTER_R0_AUTHORITY)


def clean_v53_authority(static):
    config = static["configuration"]
    keys = ("clean_common_cpu_paid_record_lane_v1_additions", "clean_store_entitlement_adapter_r0_additions")
    groups = tuple(tuple(tuple(row) for row in config.get(key, [])) for key in keys)
    present = tuple(key in config for key in keys)
    need((present == (False, False) and groups == ((), ())) or
         (present == (True, True) and groups == (CLEAN_COMMON_CPU_PAID_RECORD_LANE_V1_AUTHORITY,
          CLEAN_STORE_ENTITLEMENT_ADAPTER_R0_AUTHORITY)),
         "exact combined standalone record-lane and Store entitlement adapter source authority")
    return groups[0] + groups[1]


# Exact standalone product operation policy source authority; never a configured root target.
CLEAN_V54_AUTHORITY = (
    ("include/flitz/commerce/store_product_operation_policy_r0.hpp", "header"),
    ("tests/store_product_operation_policy_r0_tests.cpp", "potential-TU"),
)


def clean_v54_authority(static):
    config = static["configuration"]
    key = "clean_store_product_operation_policy_r0_additions"
    snapshot = tuple(tuple(row) for row in config.get(key, []))
    present = key in config
    need((not present and snapshot == ()) or (present and snapshot == CLEAN_V54_AUTHORITY),
         "exact standalone product operation policy source authority")
    return snapshot


# Exact standalone CFAPI failed-completion source authority; never a configured root target.
CLEAN_V55_AUTHORITY = (
    ("src/clean_cfapi_failed_completion_r0.hpp", "header"),
    ("tests/test_clean_cfapi_failed_completion_r0.cpp", "potential-TU"),
)


def clean_v55_authority(static):
    config = static["configuration"]
    key = "clean_cfapi_failed_completion_r0_additions"
    snapshot = tuple(tuple(row) for row in config.get(key, []))
    present = key in config
    need((not present and snapshot == ()) or (present and snapshot == CLEAN_V55_AUTHORITY),
         "exact standalone CFAPI failed-completion source authority")
    return snapshot


# Exact distinct new17 fixture17 and Phase A gateway source authority; never a configured root target.
CLEAN_V56_AUTHORITY = (
    ("clean_product/p1_ready_go_fixture17_authority_r0.hpp", "header"),
    ("clean_product/p1_ready_go_fixture17_authority_r0_tests.cpp", "potential-TU"),
    ("clean_product/p1_ready_go_native_borrow_gateway_r0_compile_only.cpp", "potential-TU"),
)


def clean_v56_authority(static):
    config = static["configuration"]
    key = "clean_product_p1_ready_go_fixture17_gateway_r0_additions"
    snapshot = tuple(tuple(row) for row in config.get(key, []))
    present = key in config
    need((not present and snapshot == ()) or (present and snapshot == CLEAN_V56_AUTHORITY),
         "exact distinct new17 gateway source authority")
    return snapshot


# Exact tiny new17 gateway entry source authority; never a configured root target.
CLEAN_V57_AUTHORITY = (
    ("clean_product/p1_ready_go_native_borrow_gateway_r0_entry_test.cpp", "potential-TU"),
)


def clean_v57_authority(static):
    config = static["configuration"]
    key = "clean_product_p1_ready_go_gateway_entry_r0_additions"
    snapshot = tuple(tuple(row) for row in config.get(key, []))
    present = key in config
    need((not present and snapshot == ()) or (present and snapshot == CLEAN_V57_AUTHORITY),
         "exact tiny new17 gateway entry source authority")
    return snapshot


# Exact current default-OFF grouped mixed1024 research test only.
NATIVE_GROUPED_MIXED1024_R2_AUTHORITY = (
    ('tests/test_grouped_mixed1024_continuity_r2.cpp', "potential-TU"),
)


def native_grouped_mixed1024_r2_authority(static):
    config = static["configuration"]
    key = 'native_grouped_mixed1024_r2_additions'
    snapshot = tuple(tuple(row) for row in config.get(key, []))
    present = key in config
    need((not present and snapshot == ()) or (present and snapshot == NATIVE_GROUPED_MIXED1024_R2_AUTHORITY),
         "exact grouped mixed1024 R2 source authority")
    return snapshot


# Exact dormant portable native-UI controller pair; no configured root target.
CLEAN_V59_AUTHORITY = (
    ("clean_product/p2_clean_native_ui_controller.hpp", "header"),
    ("clean_product/p2_clean_native_ui_controller_tests.cpp", "potential-TU"),
)


def clean_v59_authority(static):
    config = static["configuration"]
    key = "clean_product_p2_native_ui_controller_r0_additions"
    snapshot = tuple(tuple(row) for row in config.get(key, []))
    present = key in config
    need((not present and snapshot == ()) or (present and snapshot == CLEAN_V59_AUTHORITY),
         "exact dormant portable native UI controller source authority")
    return snapshot


# Exact QA-only portable CMake root; no target added to the configured product roots.
CLEAN_V60_AUTHORITY = (
    ("tests/coverage_clean_portable/CMakeLists.txt", "cmake"),
)


def clean_v60_authority(static):
    config = static["configuration"]
    key = "clean_portable_qa17_coverage_r0_additions"
    snapshot = tuple(tuple(row) for row in config.get(key, []))
    present = key in config
    need((not present and snapshot == ()) or (present and snapshot == CLEAN_V60_AUTHORITY),
         "exact clean portable QA17 CMake source authority")
    return snapshot


# Exact standalone portable CFAPI detach evidence header/test pair; root config unchanged.
CLEAN_V61_AUTHORITY = (
    ("src/clean_cfapi_detach_evidence.hpp", "header"),
    ("tests/test_clean_cfapi_detach_evidence.cpp", "potential-TU"),
)


def clean_v61_authority(static):
    config = static["configuration"]
    key = "clean_cfapi_detach_evidence_r0a_additions"
    snapshot = tuple(tuple(row) for row in config.get(key, []))
    present = key in config
    need((not present and snapshot == ()) or (present and snapshot == CLEAN_V61_AUTHORITY),
         "exact portable CFAPI detach evidence source authority")
    return snapshot


# Exact one standalone portable/native shared directory path header; graph unchanged.
CLEAN_V62_AUTHORITY = (
    ("src/clean_cfapi_directory_path_plan.hpp", "header"),
)


def clean_v62_authority(static):
    config = static["configuration"]
    key = "clean_cfapi_directory_path_plan_r0_additions"
    snapshot = tuple(tuple(row) for row in config.get(key, []))
    present = key in config
    need((not present and snapshot == ()) or (present and snapshot == CLEAN_V62_AUTHORITY),
         "exact portable CFAPI directory path source authority")
    return snapshot


# Exact original root portable optional targets; this separate configuration is never the default.
EXTENDED_OPTIONS = (
    "FLITZFS_BUILD_FIXED_CARRIER_RESEARCH",
    "FLITZFS_BUILD_LEGACY_CODEC_RESEARCH",
    "FLITZFS_BUILD_STORE_COMPARISON",
    "FLITZFS_BUILD_STORE_CRASH_PROBE",
)
EXTENDED_CONFIGURED = (
    ("flitzfs_fixed_file_carrier_tests", "tests/test_fixed_file_carrier.cpp", "cxx",
     "CMakeFiles/flitzfs_fixed_file_carrier_tests.dir/tests/test_fixed_file_carrier.cpp.o",
     ("-I", "@SOURCE@/src", "-I", "@SOURCE@/include", "-O3", "-DNDEBUG", "-std=gnu++20")),
    ("flitzfs_legacy_migration_compressed_tests", "tests/test_legacy_migration_compressed.cpp", "cxx",
     "CMakeFiles/flitzfs_legacy_migration_compressed_tests.dir/tests/test_legacy_migration_compressed.cpp.o",
     ("-I", "@SOURCE@/src", "-I", "@SOURCE@/tests", "-I", "@SOURCE@/include", "-O3", "-DNDEBUG", "-std=gnu++20")),
    ("flitzfs_store_comparison", "tests/store_comparison.cpp", "cxx",
     "CMakeFiles/flitzfs_store_comparison.dir/tests/store_comparison.cpp.o",
     ("-DFLITZFS_CURRENT_STORE=1", "-I", "@SOURCE@/include", "-O3", "-DNDEBUG", "-std=gnu++20")),
    ("flitzfs_store_crash_probe", "tests/store_crash_probe.cpp", "cxx",
     "CMakeFiles/flitzfs_store_crash_probe.dir/tests/store_crash_probe.cpp.o",
     ("-I", "@SOURCE@/src", "-I", "@SOURCE@/include", "-O3", "-DNDEBUG", "-std=gnu++20")),
)

# This third independently selected configuration is current C19 only.
RECEIPT_OPTION = "FLITZFS_BUILD_PORTABLE_RECEIPT_RESEARCH"
RECEIPT_ROOT_PIN = (
    136486, "48e94db9ceb2b6b17e5ada7afba43a4f4363755f48b16c406bf9261931b3a90f",
    "b3964d9669c7f0b3454d1c98fa09e7e9d36d8e01",
)
PROJECTION_OPTION = "FLITZFS_BUILD_LOCAL_PROJECTION_RESEARCH"
PROJECTION_ROOT_PIN = (
    137983, "aa3197de59d3a89a1f3beab4f9ff385cf27157990b973cedaedbadace5f8e31f",
    "4af210677000b87aa6c279b57d89654d9cae58d2",
)
GROUPED_OVERWRITE_RETENTION_ROOT_PIN = (
    138248, "01a143de52253c87f38153daa59363983d0e647e4142869627da381a910f8f28",
    "e588e261f6589d6ea6646cc5a55db5998337108f",
)
GROUPED_MIXED_OPTION = "FLITZFS_BUILD_GROUPED_MIXED_RESEARCH"
GROUPED_MIXED_ROOT_PIN = (
    139114, "b61d53b51ccd0d9e620f55feabcc779291401ee70c19a7438a1c6f3a2e34e5fe",
    "f78a61968b7c2d6f73158ac75a8ff3c0e0d6b0b9",
)
RECEIPT_CONFIGURED = (
    ("flitzfs_h10_c4_durable_receipt_controls", "tests/hosted_h10_c4_durable_receipt_controls.cpp", "cxx",
     "CMakeFiles/flitzfs_h10_c4_durable_receipt_controls.dir/tests/hosted_h10_c4_durable_receipt_controls.cpp.o",
     ("-O3", "-DNDEBUG", "-std=gnu++20")),
    ("flitzfs_h10_c4d_witness_model_controls", "tests/hosted_h10_c4d_witness_model_controls.cpp", "cxx",
     "CMakeFiles/flitzfs_h10_c4d_witness_model_controls.dir/tests/hosted_h10_c4d_witness_model_controls.cpp.o",
     ("-O3", "-DNDEBUG", "-std=gnu++20")),
)


def need(ok, reason):
    if not ok:
        raise ValueError(reason)


def digest(raw):
    return hashlib.sha256(raw).hexdigest()


def native_blob(raw):
    return hashlib.sha1(b"blob " + str(len(raw)).encode() + b"\0" + raw).hexdigest()


def unique(rows):
    out = {}
    for key, value in rows:
        need(key not in out, "duplicate JSON key")
        out[key] = value
    return out


def refuse_number(_):
    raise ValueError("unexpected JSON number")


def relative(path):
    need(type(path) is str and 0 < len(path) <= 1024 and SOURCE_LEAF.fullmatch(path)
         and all(part not in (".", "..") for part in path.split("/")), "relative source role")
    return path


def absolute(path):
    need(type(path) is str and 0 < len(path) <= 4096 and path.startswith("/")
         and not path.startswith("//") and not any(ord(ch) < 32 or ord(ch) > 126 for ch in path)
         and "\\" not in path, "absolute role")
    q = PurePosixPath(path)
    need(str(q) == path and path != "/" and ".." not in q.parts, "canonical absolute role")
    return path


def inside(path, root):
    return path == root or path.startswith(root + "/")


def below(path, root):
    path = absolute(path)
    need(path.startswith(root + "/"), "outside enrolled root")
    return relative(path[len(root) + 1:])


def load_policy(raw):
    need(type(raw) is bytes and len(raw) == POLICY_BYTES and digest(raw) == POLICY_SHA,
         "exact independently enrolled policy")
    doc = json.loads(raw.decode("utf-8"), object_pairs_hook=unique,
                     parse_constant=refuse_number, parse_float=refuse_number)
    need(type(doc) is dict and doc.keys() == {
        "schema", "status", "sourceCommit", "sourceTree", "c1Commit", "c1Tree",
        "c1CompileDB", "material", "sourceCensus", "cmakeCensus", "includes",
        "configured", "options", "counts"
    } and doc["schema"] == "flitz-fs-clang-l0-expected-source-config-v1"
         and doc["sourceCommit"] == "39d9c0099e493796c81c8425aea1d372b6864caa"
         and doc["sourceTree"] == POLICY_ROOT, "exact policy subject")
    material = {}
    prior = ""
    for row in doc["material"]:
        need(type(row) is list and len(row) == 4, "material pin shape")
        path, count, sha, git = row
        relative(path)
        need(path > prior and type(count) is int and 0 < count <= 16*1024*1024
             and type(sha) is str and SHA256.fullmatch(sha)
             and type(git) is str and SHA1.fullmatch(git), "material pin")
        material[path] = (count, sha, git)
        prior = path
    census = {}
    for row in doc["sourceCensus"]:
        need(type(row) is list and len(row) == 4, "source census role")
        path, kind, count, git = row
        relative(path)
        need(path not in census and kind in ("potential-TU", "header") and type(count) is int
             and 0 < count <= 16*1024*1024 and type(git) is str and SHA1.fullmatch(git),
             "source census identity")
        if path in material:
            need((count, git) == (material[path][0], material[path][2]), "source enrollment parity")
        census[path] = kind
    selected = set()
    objects = set()
    for row in doc["configured"]:
        need(type(row) is list and len(row) == 5, "baseline configured row")
        target, path, lang, obj, flags = row
        relative(path)
        relative(obj)
        need(type(target) is str and TARGET.fullmatch(target)
             and path in material and census.get(path) == "potential-TU"
             and lang in ("c", "cxx") and (lang == "c") == path.endswith(".c")
             and obj == "CMakeFiles/" + target + ".dir/" + path + ".o"
             and (target, path) not in selected and obj not in objects
             and type(flags) is list and flags and all(type(x) is str for x in flags),
             "baseline configured identity")
        selected.add((target, path))
        objects.add(obj)
    distinct = {path for target, path in selected}
    need(type(doc["counts"]) is dict and type(doc["counts"].get("material")) is int
         and type(doc["counts"].get("materialBytes")) is int
         and doc["counts"]["material"] == len(material)
         and doc["counts"]["materialBytes"] == sum(x[0] for x in material.values()),
         "policy material conservation")
    need(len(material) == 468 and sum(x[0] for x in material.values()) == 9840538
         and len(census) == 449 and sum(x == "potential-TU" for x in census.values()) == 245
         and sum(x == "header" for x in census.values()) == 204
         and len(selected) == 165 and len({target for target, path in selected}) == 107
         and len(distinct) == 157 and len(set(census) - set(material)) == 1
         and len({path for path, kind in census.items() if kind == "potential-TU"} - distinct) == 88,
         "baseline conservation")
    return doc


def verify_tracked_tree(raw, doc):
    """Join actual Git ls-tree -r -z --full-tree HEAD to exact enrolled roles.

    This is metadata-only. The ordinary actor must verify the live Git image,
    exact checkout HEAD, original streams and physical selected source bodies.
    No -l is requested: a sparse promisor checkout must not fetch omitted blobs.
    Physical selected material separately verifies exact extents and body hashes.
    Nonconventional extensions (including .inc) are not silently called covered.
    """
    need(type(raw) is bytes and 0 < len(raw) <= 4*1024*1024 and raw.endswith(b"\0"),
         "tracked tree extent")
    rows = raw[:-1].split(b"\0")
    need(0 < len(rows) <= 8192, "tracked tree census")
    files = {}
    ordinary = {}
    cmake = {}
    tu = {".c", ".cc", ".cpp", ".cxx", ".c++", ".cu", ".hip"}
    headers = {".h", ".hh", ".hpp", ".hxx", ".h++", ".cuh"}
    for record in rows:
        meta, sep, body = record.partition(b"\t")
        need(sep and body and len(body) <= 4096, "tracked tree row")
        match = re.fullmatch(rb"(100644|100755|120000|160000) (blob|commit) ([a-f0-9]{40})", meta)
        need(match is not None, "tracked object grammar")
        mode, role, oid = (x.decode("ascii") for x in match.groups())
        need((mode == "160000") == (role == "commit"), "tracked object type")
        try:
            path = body.decode("utf-8", "strict")
        except UnicodeError as error:
            raise ValueError("tracked path encoding") from error
        need(path not in files and not any(ord(ch) < 32 or ord(ch) == 127 for ch in path)
             and all(part not in ("", ".", "..") for part in path.split("/")), "tracked path grammar")
        files[path] = (mode, oid)
        leaf = PurePosixPath(path)
        ext = leaf.suffix.lower()
        if ext in tu or ext in headers:
            relative(path)
            need(mode in ("100644", "100755"), "tracked conventional source role")
            ordinary[path] = ("potential-TU" if ext in tu else "header", oid)
        if leaf.name.lower() == "cmakelists.txt" or ext == ".cmake":
            relative(path)
            need(mode in ("100644", "100755"), "tracked CMake role")
            cmake[path] = oid
    need(ordinary == {path: (kind, oid) for path, kind, count, oid in doc["sourceCensus"]}
         and cmake == {path: oid for path, count, oid in doc["cmakeCensus"]},
         "complete tracked source and CMake census")
    for path, count, sha, oid in doc["material"]:
        actual = files.get(path)
        need(actual is not None and actual[0] in ("100644", "100755")
             and actual[1] == oid, "tracked material identity")
    return {"state": "TRACKED_SOURCE_METADATA_JOIN_ONLY",
            "tracked_total": len(files), "conventional": len(ordinary), "cmake": len(cmake),
            "material": len(doc["material"]), "raw": {"bytes": len(raw), "sha256": digest(raw)},
            "repository_coverage": "UNASSESSED"}


def verify_material(material, pins):
    """Values must be independently read exact ordinary source bytes."""
    need(type(material) is dict and type(pins) is list
         and 0 < len(pins) <= 1024 and len(material) == len(pins), "material role roster")
    expected = set()
    total = 0
    for row in pins:
        need(type(row) is list and len(row) == 4, "material role pin")
        path, count, sha, git = row
        relative(path)
        need(path not in expected and path in material and type(count) is int
             and 0 < count <= 16*1024*1024, "material extent")
        raw = material[path]
        need(type(raw) is bytes and len(raw) == count and digest(raw) == sha
             and native_blob(raw) == git, "actual source bytes")
        total += len(raw)
        need(total <= 32*1024*1024, "aggregate source material extent")
        expected.add(path)
    need(set(material) == expected, "complete source material set")
    return total


def exact_cache(raw, source, build, compiler, options):
    need(type(raw) is bytes and 0 < len(raw) <= 1024*1024, "cache extent")
    data = raw.decode("utf-8").splitlines()
    values = {}
    for row in data:
        if not row or row.startswith(("#", "//")):
            continue
        name, sep, payload = row.partition(":")
        kind, eq, value = payload.partition("=")
        need(sep and eq and name and name not in values, "cache role grammar")
        values[name] = (kind, value)
    for name, value in options.items():
        need(values.get(name) == ("BOOL", value), "actual profile option")
    # Earlier exact CMake bodies did not declare this option. Do not admit
    # an injected later option in a historical cache, or ON in the base.
    if RECEIPT_OPTION not in options:
        need(RECEIPT_OPTION not in values, "foreign receipt profile option")
    if PROJECTION_OPTION not in options:
        need(PROJECTION_OPTION not in values, "foreign local projection profile option")
    else:
        need(options[PROJECTION_OPTION] == "OFF", "local projection remains unconfigured")
    if GROUPED_MIXED_OPTION not in options:
        need(GROUPED_MIXED_OPTION not in values, "foreign grouped mixed profile option")
    else:
        need(options[GROUPED_MIXED_OPTION] == "OFF", "grouped mixed remains unconfigured")
    for name, item in {
        "FLITZFS_DOKAN_SDK": ("PATH", ""),
        "CMAKE_EXPORT_COMPILE_COMMANDS": ("BOOL", "ON"),
        "CMAKE_BUILD_TYPE": ("STRING", "Release"),
        "CMAKE_GENERATOR": ("INTERNAL", "Unix Makefiles"),
        "CMAKE_HOME_DIRECTORY": ("INTERNAL", source),
        "CMAKE_CACHEFILE_DIR": ("INTERNAL", build),
    }.items():
        need(values.get(name) == item, "actual cache context")
    for lang, key in (("C", "c"), ("CXX", "cxx")):
        actual = values.get("CMAKE_" + lang + "_COMPILER")
        need(actual is not None and actual[0] in ("FILEPATH", "STRING")
             and actual[1] == compiler[key], "actual cache compiler")
    for name in ("CMAKE_TOOLCHAIN_FILE", "CMAKE_C_COMPILER_LAUNCHER", "CMAKE_CXX_COMPILER_LAUNCHER",
                 "CMAKE_C_FLAGS", "CMAKE_CXX_FLAGS", "CMAKE_EXE_LINKER_FLAGS",
                 "CMAKE_MODULE_LINKER_FLAGS", "CMAKE_SHARED_LINKER_FLAGS", "CMAKE_STATIC_LINKER_FLAGS"):
        need(name not in values or values[name][1] == "", "unexpected ambient build policy")
    return {"bytes": len(raw), "sha256": digest(raw)}


def root_observed(source_material, pin):
    raw = source_material.get("CMakeLists.txt")
    return (type(raw) is bytes and len(raw) == pin[0]
            and digest(raw) == pin[1] and native_blob(raw) == pin[2])


def projection_root_observed(source_material):
    return (root_observed(source_material, PROJECTION_ROOT_PIN)
            or root_observed(source_material, GROUPED_OVERWRITE_RETENTION_ROOT_PIN)
            or root_observed(source_material, GROUPED_MIXED_ROOT_PIN))


def receipt_root_observed(source_material):
    return (root_observed(source_material, RECEIPT_ROOT_PIN)
            or projection_root_observed(source_material))


def derive_current_policy(reference_raw, static_raw, observation, material_gate):
    """Only the fixed historical reference and verified current native observation."""
    reference = load_policy(reference_raw)
    need(type(observation) is dict and set(observation) ==
         {"head", "tree", "manifest", "commit", "rows", "bodies", "summary"},
         "current observation shape")
    doc = material_gate.compose_current_policy(
        reference, static_raw, observation["manifest"], observation["commit"],
        observation["rows"], observation["head"], observation["tree"], observation["bodies"])
    need(RECEIPT_OPTION not in doc["options"] and PROJECTION_OPTION not in doc["options"]
         and GROUPED_MIXED_OPTION not in doc["options"],
         "historical optional profile absence")
    static = material_gate.decode_static(static_raw)
    p1 = tuple(tuple(row) for row in static["configuration"].get("cfapi_p1_additions", []))
    need(p1 in ((), CFAPI_P1_AUTHORITY)
         and bool(p1) == projection_root_observed(observation["bodies"]), "exact local projection root authority")
    clean = tuple(tuple(row) for row in static["configuration"].get("clean_generation_additions", []))
    v22 = clean_v22_authority(static)
    v23 = clean_v23_authority(static)
    v24 = clean_v24_authority(static)
    v25 = store_feature_policy_authority(static)
    v26 = clean_cfapi_emit_authority(static)
    v27 = clean_persistent_vault_authority(static)
    v28 = clean_native_bridge_authority(static)
    v29 = clean_v29_authority(static)
    v30 = clean_v30_authority(static)
    v31 = clean_v31_authority(static)
    v32 = clean_v32_authority(static)
    v33 = clean_v33_authority(static)
    v34 = clean_v34_authority(static)
    v35 = clean_v35_authority(static)
    v36 = clean_v36_authority(static)
    v37 = clean_v37_authority(static)
    v38 = clean_v38_authority(static)
    v39 = clean_v39_authority(static)
    v40 = clean_v40_authority(static)
    v41 = clean_v41_authority(static)
    v42 = clean_v42_authority(static)
    v43 = clean_v43_authority(static)
    v44 = clean_v44_authority(static)
    v45 = clean_v45_authority(static)
    v46 = clean_v46_authority(static)
    v47 = clean_v47_authority(static)
    v48 = clean_v48_authority(static)
    v49 = clean_v49_authority(static)
    v50 = clean_v50_authority(static)
    v51 = clean_v51_authority(static)
    v52 = clean_v52_authority(static)
    v53 = clean_v53_authority(static)
    v54 = clean_v54_authority(static)
    v55 = clean_v55_authority(static)
    v56 = clean_v56_authority(static)
    v57 = clean_v57_authority(static)
    v58 = native_grouped_mixed1024_r2_authority(static)
    v59 = clean_v59_authority(static)
    v60 = clean_v60_authority(static)
    v61 = clean_v61_authority(static)
    v62 = clean_v62_authority(static)
    need(clean in ((), CLEAN_GENERATION_AUTHORITY) and (not clean or p1 == CFAPI_P1_AUTHORITY),
         "exact independent clean generation source authority")
    need(v22 in ((), CLEAN_V22_AUTHORITY) and (not v22 or clean == CLEAN_GENERATION_AUTHORITY),
         "exact independent paired clean recovery and range source authority")
    need(v23 in ((), CLEAN_V23_AUTHORITY) and (not v23 or v22 == CLEAN_V22_AUTHORITY),
         "exact independent paired clean cold reopen and ticket source authority")
    need(v24 in ((), CLEAN_V24_AUTHORITY) and (not v24 or v23 == CLEAN_V23_AUTHORITY),
         "exact combined clean native transport, vault and request ledger source authority")
    need(v25 in ((), STORE_FEATURE_POLICY_AUTHORITY) and (not v25 or v24 == CLEAN_V24_AUTHORITY),
         "exact independent Store feature policy source authority")
    need(v26 in ((), CLEAN_CFAPI_EMIT_AUTHORITY) and (not v26 or v25 == STORE_FEATURE_POLICY_AUTHORITY),
         "exact independent clean CFAPI emit source authority")
    need(v27 in ((), CLEAN_PERSISTENT_VAULT_AUTHORITY) and (not v27 or v26 == CLEAN_CFAPI_EMIT_AUTHORITY),
         "exact independent clean persistent vault source authority")
    need(v28 in ((), CLEAN_NATIVE_BRIDGE_AUTHORITY) and (not v28 or v27 == CLEAN_PERSISTENT_VAULT_AUTHORITY),
         "exact paired clean native continuation and emit claim bridge source authority")
    need(v29 in ((), CLEAN_V29_AUTHORITY) and (not v29 or v28 == CLEAN_NATIVE_BRIDGE_AUTHORITY),
         "exact combined clean local capacity and measured native persistent metadata source authority")
    need(v30 in ((), CLEAN_DIRTY_WRITEBACK_JOURNAL_AUTHORITY) and (not v30 or v29 == CLEAN_V29_AUTHORITY),
         "exact independent dirty writeback journal source authority")
    need(v31 in ((), CLEAN_PRODUCT_SEED_AUTHORITY) and (not v31 or v30 == CLEAN_DIRTY_WRITEBACK_JOURNAL_AUTHORITY),
         "exact independent clean product seed source authority")
    need(v32 in ((), CLEAN_BOUNDED_COMPRESSION_RESEARCH_AUTHORITY) and (not v32 or v31 == CLEAN_PRODUCT_SEED_AUTHORITY),
         "exact independent bounded compression research source authority")
    need(v33 in ((), CLEAN_COMMITTED_READONLY_SNAPSHOT_AUTHORITY) and (not v33 or v32 == CLEAN_BOUNDED_COMPRESSION_RESEARCH_AUTHORITY),
         "exact independent committed read-only snapshot source authority")
    need(v34 in ((), CLEAN_NATIVE_SNAPSHOT_REGRESSION_AUTHORITY) and (not v34 or v33 == CLEAN_COMMITTED_READONLY_SNAPSHOT_AUTHORITY),
         "exact independent native snapshot regression source authority")
    need(v35 in ((), CLEAN_NATIVE_CANCEL_MODEL_AUTHORITY) and (not v35 or v34 == CLEAN_NATIVE_SNAPSHOT_REGRESSION_AUTHORITY),
         "exact independent portable native cancel model source authority")
    need(v36 in ((), CLEAN_NATIVE_SNAPSHOT_COMBINED_AUTHORITY) and (not v36 or v35 == CLEAN_NATIVE_CANCEL_MODEL_AUTHORITY),
         "exact independent native snapshot combined source authority")
    need(v37 in ((), CLEAN_STORE_PROVIDER_OWNER_AUTHORITY) and (not v37 or v36 == CLEAN_NATIVE_SNAPSHOT_COMBINED_AUTHORITY),
         "exact independent Store provider owner source authority")
    need(v38 in ((), CLEAN_NATIVE_CALLER_TOKEN_METADATA_AUTHORITY) and (not v38 or v37 == CLEAN_STORE_PROVIDER_OWNER_AUTHORITY),
         "exact independent native caller token metadata source authority")
    need(v39 in ((), CLEAN_PRODUCT_WINDOWS_CLI_AUTHORITY) and (not v39 or v38 == CLEAN_NATIVE_CALLER_TOKEN_METADATA_AUTHORITY),
         "exact independent clean Windows product CLI source authority")
    need(v40 in ((), CLEAN_NATIVE_CANCEL_FIXTURE_AUTHORITY) and (not v40 or v39 == CLEAN_PRODUCT_WINDOWS_CLI_AUTHORITY),
         "exact independent native cancellation fixture source authority")
    need(v41 in ((), CLEAN_PRODUCT_P1_RUNTIME_MODELS_AUTHORITY) and (not v41 or v40 == CLEAN_NATIVE_CANCEL_FIXTURE_AUTHORITY),
         "exact independent P1 runtime model source authority")
    need(v42 in ((), CLEAN_COMMON_CPU_BLOCK_AUTHORITY) and (not v42 or v41 == CLEAN_PRODUCT_P1_RUNTIME_MODELS_AUTHORITY),
         "exact independent common CPU block source authority")
    need(v43 in ((), CLEAN_FS_FIXED16_GROUPING_AUTHORITY) and (not v43 or v42 == CLEAN_COMMON_CPU_BLOCK_AUTHORITY),
         "exact independent FS fixed16 grouping source authority")
    need(v44 in ((), CLEAN_PRODUCT_P1_READY_GO_TEST_AUTHORITY) and (not v44 or v43 == CLEAN_FS_FIXED16_GROUPING_AUTHORITY),
         "exact independent P1 READY/GO test-only source authority")
    need(v45 in ((), CLEAN_PRODUCT_P1_PARENT_CAPTURE_COMPILE_AUTHORITY) and (not v45 or v44 == CLEAN_PRODUCT_P1_READY_GO_TEST_AUTHORITY),
         "exact independent P1 parent/capture compile-only source authority")
    need(v46 in ((), CLEAN_PRODUCT_P1_CLEAN_FILE_UI_FIXTURE_AUTHORITY) and (not v46 or v45 == CLEAN_PRODUCT_P1_PARENT_CAPTURE_COMPILE_AUTHORITY),
         "exact independent P1 clean file UI fixture source authority")
    need(v47 in ((), CLEAN_PRODUCT_P1_CLEAN_FILE_UI_RECEIPT_BRIDGE_AUTHORITY) and (not v47 or v46 == CLEAN_PRODUCT_P1_CLEAN_FILE_UI_FIXTURE_AUTHORITY),
         "exact independent P1 clean file UI receipt bridge source authority")
    need(v48 in ((), CLEAN_FS_FIXED16_COW_REUSE_AUTHORITY) and (not v48 or v47 == CLEAN_PRODUCT_P1_CLEAN_FILE_UI_RECEIPT_BRIDGE_AUTHORITY),
         "exact independent fixed16 COW reuse source authority")
    need(v49 in ((), CLEAN_PRODUCT_P1_BORROW_NO_CHILD_AUTHORITY) and (not v49 or v48 == CLEAN_FS_FIXED16_COW_REUSE_AUTHORITY),
         "exact independent P1 borrow-aware no-child source authority")
    need(v50 in ((), CLEAN_PRODUCT_P1_FILE_CONFIRMATION_AUTHORITY) and
         (not v50 or (v49 == CLEAN_PRODUCT_P1_BORROW_NO_CHILD_AUTHORITY and v47 == CLEAN_PRODUCT_P1_CLEAN_FILE_UI_RECEIPT_BRIDGE_AUTHORITY)),
         "exact independent P1 file confirmation source authority")
    need(v51 in ((), CLEAN_PRODUCT_P1_FAKE_PUBLICATION_MODELS_AUTHORITY) and
         (not v51 or v50 == CLEAN_PRODUCT_P1_FILE_CONFIRMATION_AUTHORITY),
         "exact independent P1 fake publication models source authority")
    need(v52 in ((), CLEAN_PRODUCT_P1_CFAPI_LOCAL_PROJECTION_R0_AUTHORITY) and
         (not v52 or v51 == CLEAN_PRODUCT_P1_FAKE_PUBLICATION_MODELS_AUTHORITY),
         "exact independent P1 CFAPI local projection source authority")
    need(v53 in ((), CLEAN_V53_AUTHORITY) and
         (not v53 or v52 == CLEAN_PRODUCT_P1_CFAPI_LOCAL_PROJECTION_R0_AUTHORITY),
          "exact combined standalone record-lane and Store entitlement adapter source authority")
    need(v54 in ((), CLEAN_V54_AUTHORITY) and (not v54 or v53 == CLEAN_V53_AUTHORITY),
         "exact standalone product operation policy source authority")
    need(v55 in ((), CLEAN_V55_AUTHORITY) and (not v55 or v54 == CLEAN_V54_AUTHORITY),
         "exact standalone CFAPI failed-completion source authority")
    need(v56 in ((), CLEAN_V56_AUTHORITY) and (not v56 or v55 == CLEAN_V55_AUTHORITY),
         "exact distinct new17 gateway source authority")
    need(v57 in ((), CLEAN_V57_AUTHORITY) and (not v57 or v56 == CLEAN_V56_AUTHORITY),
         "exact tiny new17 gateway entry source authority")
    need(v58 in ((), NATIVE_GROUPED_MIXED1024_R2_AUTHORITY) and (not v58 or v57 == CLEAN_V57_AUTHORITY)
         and bool(v58) == root_observed(observation["bodies"], GROUPED_MIXED_ROOT_PIN),
         "exact grouped mixed1024 root and source authority")
    need(v59 in ((), CLEAN_V59_AUTHORITY) and (not v59 or v58 == NATIVE_GROUPED_MIXED1024_R2_AUTHORITY),
         "exact dormant portable native UI controller source authority")
    need(v60 in ((), CLEAN_V60_AUTHORITY) and (not v60 or v59 == CLEAN_V59_AUTHORITY),
         "exact clean portable QA17 CMake source authority")
    need(v61 in ((), CLEAN_V61_AUTHORITY) and (not v61 or v60 == CLEAN_V60_AUTHORITY),
         "exact portable CFAPI detach evidence source authority")
    need(v62 in ((), CLEAN_V62_AUTHORITY) and (not v62 or v61 == CLEAN_V61_AUTHORITY),
         "exact portable CFAPI directory path source authority")
    if v58:
        doc = {**doc, "options": {**doc["options"], GROUPED_MIXED_OPTION: "OFF"}}
    if receipt_root_observed(observation["bodies"]):
        doc = {**doc, "options": {**doc["options"], RECEIPT_OPTION: "OFF"}}
    if p1:
        doc = {**doc, "options": {**doc["options"], PROJECTION_OPTION: "OFF"}}
    return doc


def extended_policy(doc):
    """Derive only the exact separately selected four-context prospective graph."""
    counts = doc["counts"]
    geometry = tuple(counts[key] for key in ("material", "sourceRoles", "potentialTU", "headers", "cmakeRoles",
                                             "configuredRows", "configuredTargets", "configuredDistinctTU",
                                             "notConfiguredTU"))
    need(geometry in ((513, 484, 253, 231, 17, 166, 107, 158, 95),
                      (520, 490, 255, 235, 18, 166, 107, 158, 97),
                      (522, 492, 256, 236, 18, 166, 107, 158, 98),
                      (527, 496, 257, 239, 19, 166, 107, 158, 99),
                      (530, 499, 259, 240, 19, 166, 107, 158, 101),
                      (535, 503, 261, 242, 20, 166, 107, 158, 103),
                      (539, 507, 263, 244, 20, 166, 107, 158, 105),
                      (544, 512, 265, 247, 20, 166, 107, 158, 107),
                      (554, 522, 272, 250, 20, 166, 107, 158, 114),
                      (556, 524, 273, 251, 20, 166, 107, 158, 115),
                      (558, 526, 274, 252, 20, 166, 107, 158, 116),
                      (560, 528, 275, 253, 20, 166, 107, 158, 117),
                      (568, 536, 280, 256, 20, 166, 107, 158, 122),
                      (574, 542, 284, 258, 20, 166, 107, 158, 126),
                      (576, 544, 285, 259, 20, 166, 107, 158, 127),
                      (581, 548, 288, 260, 21, 166, 107, 158, 130),
                      (588, 555, 291, 264, 21, 166, 107, 158, 133),
                      (590, 557, 292, 265, 21, 166, 107, 158, 134),
                      (592, 559, 292, 267, 21, 166, 107, 158, 134),
                      (594, 561, 293, 268, 21, 166, 107, 158, 135),
                      (596, 563, 295, 268, 21, 166, 107, 158, 137),
                      (598, 565, 296, 269, 21, 166, 107, 158, 138),
                      (599, 566, 297, 269, 21, 166, 107, 158, 139),
                      (600, 567, 298, 269, 21, 166, 107, 158, 140),
                      (604, 571, 300, 271, 21, 166, 107, 158, 142),
                      (608, 575, 302, 273, 21, 166, 107, 158, 144),
                      (646, 612, 306, 306, 22, 166, 107, 158, 148),
                      (649, 614, 307, 307, 23, 166, 107, 158, 149),
                      (653, 618, 309, 309, 23, 166, 107, 158, 151),
                      (663, 628, 314, 314, 23, 166, 107, 158, 156),
                      (665, 630, 315, 315, 23, 166, 107, 158, 157),
                      (667, 632, 316, 316, 23, 166, 107, 158, 158),
                      (669, 634, 317, 317, 23, 166, 107, 158, 159),
                      (678, 643, 321, 322, 23, 166, 107, 158, 163),
                      (680, 645, 322, 323, 23, 166, 107, 158, 164),
                      (684, 649, 324, 325, 23, 166, 107, 158, 166),
                      (688, 653, 325, 328, 23, 166, 107, 158, 167),
                      (693, 658, 328, 330, 23, 166, 107, 158, 170),
                      (695, 660, 329, 331, 23, 166, 107, 158, 171),
                      (697, 662, 330, 332, 23, 166, 107, 158, 172),
                      (700, 665, 332, 333, 23, 166, 107, 158, 174),
                      (701, 666, 333, 333, 23, 166, 107, 158, 175),
                      (702, 667, 334, 333, 23, 166, 107, 158, 176),
                      (704, 669, 335, 334, 23, 166, 107, 158, 177),
                      (705, 669, 335, 334, 24, 166, 107, 158, 177),
                       (707, 671, 336, 335, 24, 166, 107, 158, 178),
                       (708, 672, 336, 336, 24, 166, 107, 158, 178)), "extended base geometry")
    options = dict(doc["options"])
    need((geometry[0] in (702, 704, 705, 707, 708) and options.get(GROUPED_MIXED_OPTION) == "OFF")
         or (geometry[0] not in (702, 704, 705, 707, 708) and GROUPED_MIXED_OPTION not in options),
         "extended exact grouped mixed OFF")
    need((geometry[0] in (530, 535, 539, 544, 554, 556, 558, 560, 568, 574, 576, 581, 588, 590, 592, 594, 596, 598, 599, 600, 604, 608, 646, 649, 653, 663, 665, 667, 669, 678, 680, 684, 688, 693, 695, 697, 700, 701, 702, 704, 705, 707, 708) and options.get(PROJECTION_OPTION) == "OFF") or
         (geometry[0] not in (530, 535, 539, 544, 554, 556, 558, 560, 568, 574, 576, 581, 588, 590, 592, 594, 596, 598, 599, 600, 604, 608, 646, 649, 653, 663, 665, 667, 669, 678, 680, 684, 688, 693, 695, 697, 700, 701, 702, 704, 705, 707, 708) and PROJECTION_OPTION not in options), "extended local projection remains OFF")
    need(all(options.get(key) == "OFF" for key in EXTENDED_OPTIONS)
         and all(options.get(key) == "OFF" for key in ("FLITZFS_WITH_ZSTD", "FLITZFS_REQUIRE_ZSTD",
                                                      "FLITZFS_WITH_LZ4", "FLITZFS_REQUIRE_LZ4",
                                                      "FLITZFS_BOUNDED_DIGEST_COMPARISON"))
         and options.get("FLITZFS_BUILD_TESTS") == "ON", "extended option authority")
    census = {row[0]: row[1] for row in doc["sourceCensus"]}
    enrolled = {row[0] for row in doc["material"]}
    base = doc["configured"]
    base_sources, base_targets, base_objects = ({row[index] for row in base} for index in (1, 0, 3))
    need(len(base) == 166 and len(base_sources) == 158 and len(base_targets) == 107
         and len(base_objects) == 166, "extended exact base rows")
    additions = [[target, path, language, obj, list(flags)]
                 for target, path, language, obj, flags in EXTENDED_CONFIGURED]
    need(len(additions) == len({row[1] for row in additions}) == len({row[0] for row in additions}) == 4
         and all(path in enrolled and census.get(path) == "potential-TU"
                 and path not in base_sources and target not in base_targets and obj not in base_objects
                 for target, path, _, obj, _ in additions), "extended exact new sources")
    for key in EXTENDED_OPTIONS:
        options[key] = "ON"
    new_counts = {**counts, "configuredRows": 170, "configuredTargets": 111,
                  "configuredDistinctTU": 162, "notConfiguredTU": geometry[-1] - 4}
    return {**doc, "options": options, "configured": sorted(base + additions), "counts": new_counts}


def derive_extended_current_policy(reference_raw, static_raw, observation, material_gate):
    static = material_gate.decode_static(static_raw)
    need(tuple(tuple(row) for row in static["configuration"].get("h10_stage_c4c_additions", []))
         == H10_STAGE_C4C_AUTHORITY, "extended preceding C18 authority")
    h10c4d = tuple(tuple(row) for row in static["configuration"].get("h10_stage_c4d_additions", []))
    h10c4e_a1 = tuple(tuple(row) for row in static["configuration"].get("h10_stage_c4e_a1_additions", []))
    h10c4e_b1 = tuple(tuple(row) for row in static["configuration"].get("h10_stage_c4e_b1_additions", []))
    cfapi_p1 = tuple(tuple(row) for row in static["configuration"].get("cfapi_p1_additions", []))
    clean = tuple(tuple(row) for row in static["configuration"].get("clean_generation_additions", []))
    v22 = clean_v22_authority(static)
    v23 = clean_v23_authority(static)
    v24 = clean_v24_authority(static)
    v25 = store_feature_policy_authority(static)
    v26 = clean_cfapi_emit_authority(static)
    v27 = clean_persistent_vault_authority(static)
    v28 = clean_native_bridge_authority(static)
    v29 = clean_v29_authority(static)
    v30 = clean_v30_authority(static)
    v31 = clean_v31_authority(static)
    v32 = clean_v32_authority(static)
    v33 = clean_v33_authority(static)
    v34 = clean_v34_authority(static)
    v35 = clean_v35_authority(static)
    v36 = clean_v36_authority(static)
    v37 = clean_v37_authority(static)
    v38 = clean_v38_authority(static)
    v39 = clean_v39_authority(static)
    v40 = clean_v40_authority(static)
    v41 = clean_v41_authority(static)
    v42 = clean_v42_authority(static)
    v43 = clean_v43_authority(static)
    v44 = clean_v44_authority(static)
    v45 = clean_v45_authority(static)
    v46 = clean_v46_authority(static)
    v47 = clean_v47_authority(static)
    v48 = clean_v48_authority(static)
    v49 = clean_v49_authority(static)
    v50 = clean_v50_authority(static)
    v51 = clean_v51_authority(static)
    v52 = clean_v52_authority(static)
    v53 = clean_v53_authority(static)
    v54 = clean_v54_authority(static)
    v55 = clean_v55_authority(static)
    v56 = clean_v56_authority(static)
    v57 = clean_v57_authority(static)
    v58 = native_grouped_mixed1024_r2_authority(static)
    v59 = clean_v59_authority(static)
    v60 = clean_v60_authority(static)
    v61 = clean_v61_authority(static)
    v62 = clean_v62_authority(static)
    need(h10c4d in ((), H10_STAGE_C4D_AUTHORITY) and h10c4e_a1 in ((), H10_STAGE_C4E_A1_AUTHORITY)
         and h10c4e_b1 in ((), H10_STAGE_C4E_B1_AUTHORITY)
         and (not h10c4e_a1 or h10c4d == H10_STAGE_C4D_AUTHORITY)
         and (not h10c4e_b1 or h10c4e_a1 == H10_STAGE_C4E_A1_AUTHORITY)
         and cfapi_p1 in ((), CFAPI_P1_AUTHORITY)
         and (not cfapi_p1 or h10c4e_b1 == H10_STAGE_C4E_B1_AUTHORITY)
         and clean in ((), CLEAN_GENERATION_AUTHORITY) and (not clean or cfapi_p1 == CFAPI_P1_AUTHORITY)
         and v22 in ((), CLEAN_V22_AUTHORITY) and (not v22 or clean == CLEAN_GENERATION_AUTHORITY)
         and v23 in ((), CLEAN_V23_AUTHORITY) and (not v23 or v22 == CLEAN_V22_AUTHORITY)
         and v24 in ((), CLEAN_V24_AUTHORITY) and (not v24 or v23 == CLEAN_V23_AUTHORITY)
         and v25 in ((), STORE_FEATURE_POLICY_AUTHORITY) and (not v25 or v24 == CLEAN_V24_AUTHORITY)
         and v26 in ((), CLEAN_CFAPI_EMIT_AUTHORITY) and (not v26 or v25 == STORE_FEATURE_POLICY_AUTHORITY)
         and v27 in ((), CLEAN_PERSISTENT_VAULT_AUTHORITY) and (not v27 or v26 == CLEAN_CFAPI_EMIT_AUTHORITY)
         and v28 in ((), CLEAN_NATIVE_BRIDGE_AUTHORITY) and (not v28 or v27 == CLEAN_PERSISTENT_VAULT_AUTHORITY)
         and v29 in ((), CLEAN_V29_AUTHORITY) and (not v29 or v28 == CLEAN_NATIVE_BRIDGE_AUTHORITY)
         and v30 in ((), CLEAN_DIRTY_WRITEBACK_JOURNAL_AUTHORITY) and (not v30 or v29 == CLEAN_V29_AUTHORITY)
         and v31 in ((), CLEAN_PRODUCT_SEED_AUTHORITY) and (not v31 or v30 == CLEAN_DIRTY_WRITEBACK_JOURNAL_AUTHORITY)
         and v32 in ((), CLEAN_BOUNDED_COMPRESSION_RESEARCH_AUTHORITY) and (not v32 or v31 == CLEAN_PRODUCT_SEED_AUTHORITY)
         and v33 in ((), CLEAN_COMMITTED_READONLY_SNAPSHOT_AUTHORITY) and (not v33 or v32 == CLEAN_BOUNDED_COMPRESSION_RESEARCH_AUTHORITY)
         and v34 in ((), CLEAN_NATIVE_SNAPSHOT_REGRESSION_AUTHORITY) and (not v34 or v33 == CLEAN_COMMITTED_READONLY_SNAPSHOT_AUTHORITY)
         and v35 in ((), CLEAN_NATIVE_CANCEL_MODEL_AUTHORITY) and (not v35 or v34 == CLEAN_NATIVE_SNAPSHOT_REGRESSION_AUTHORITY)
         and v36 in ((), CLEAN_NATIVE_SNAPSHOT_COMBINED_AUTHORITY) and (not v36 or v35 == CLEAN_NATIVE_CANCEL_MODEL_AUTHORITY)
         and v37 in ((), CLEAN_STORE_PROVIDER_OWNER_AUTHORITY) and (not v37 or v36 == CLEAN_NATIVE_SNAPSHOT_COMBINED_AUTHORITY)
         and v38 in ((), CLEAN_NATIVE_CALLER_TOKEN_METADATA_AUTHORITY) and (not v38 or v37 == CLEAN_STORE_PROVIDER_OWNER_AUTHORITY)
         and v39 in ((), CLEAN_PRODUCT_WINDOWS_CLI_AUTHORITY) and (not v39 or v38 == CLEAN_NATIVE_CALLER_TOKEN_METADATA_AUTHORITY)
         and v40 in ((), CLEAN_NATIVE_CANCEL_FIXTURE_AUTHORITY) and (not v40 or v39 == CLEAN_PRODUCT_WINDOWS_CLI_AUTHORITY)
         and v41 in ((), CLEAN_PRODUCT_P1_RUNTIME_MODELS_AUTHORITY) and (not v41 or v40 == CLEAN_NATIVE_CANCEL_FIXTURE_AUTHORITY)
         and v42 in ((), CLEAN_COMMON_CPU_BLOCK_AUTHORITY) and (not v42 or v41 == CLEAN_PRODUCT_P1_RUNTIME_MODELS_AUTHORITY)
         and v43 in ((), CLEAN_FS_FIXED16_GROUPING_AUTHORITY) and (not v43 or v42 == CLEAN_COMMON_CPU_BLOCK_AUTHORITY)
         and v44 in ((), CLEAN_PRODUCT_P1_READY_GO_TEST_AUTHORITY) and (not v44 or v43 == CLEAN_FS_FIXED16_GROUPING_AUTHORITY)
         and v45 in ((), CLEAN_PRODUCT_P1_PARENT_CAPTURE_COMPILE_AUTHORITY) and (not v45 or v44 == CLEAN_PRODUCT_P1_READY_GO_TEST_AUTHORITY)
         and v46 in ((), CLEAN_PRODUCT_P1_CLEAN_FILE_UI_FIXTURE_AUTHORITY) and (not v46 or v45 == CLEAN_PRODUCT_P1_PARENT_CAPTURE_COMPILE_AUTHORITY)
         and v47 in ((), CLEAN_PRODUCT_P1_CLEAN_FILE_UI_RECEIPT_BRIDGE_AUTHORITY) and (not v47 or v46 == CLEAN_PRODUCT_P1_CLEAN_FILE_UI_FIXTURE_AUTHORITY)
         and v48 in ((), CLEAN_FS_FIXED16_COW_REUSE_AUTHORITY) and (not v48 or v47 == CLEAN_PRODUCT_P1_CLEAN_FILE_UI_RECEIPT_BRIDGE_AUTHORITY)
         and v49 in ((), CLEAN_PRODUCT_P1_BORROW_NO_CHILD_AUTHORITY) and (not v49 or v48 == CLEAN_FS_FIXED16_COW_REUSE_AUTHORITY)
         and v50 in ((), CLEAN_PRODUCT_P1_FILE_CONFIRMATION_AUTHORITY) and (not v50 or (v49 == CLEAN_PRODUCT_P1_BORROW_NO_CHILD_AUTHORITY and v47 == CLEAN_PRODUCT_P1_CLEAN_FILE_UI_RECEIPT_BRIDGE_AUTHORITY))
         and v51 in ((), CLEAN_PRODUCT_P1_FAKE_PUBLICATION_MODELS_AUTHORITY) and (not v51 or v50 == CLEAN_PRODUCT_P1_FILE_CONFIRMATION_AUTHORITY)
         and v52 in ((), CLEAN_PRODUCT_P1_CFAPI_LOCAL_PROJECTION_R0_AUTHORITY) and (not v52 or v51 == CLEAN_PRODUCT_P1_FAKE_PUBLICATION_MODELS_AUTHORITY)
         and v53 in ((), CLEAN_V53_AUTHORITY) and (not v53 or v52 == CLEAN_PRODUCT_P1_CFAPI_LOCAL_PROJECTION_R0_AUTHORITY)
         and v54 in ((), CLEAN_V54_AUTHORITY) and (not v54 or v53 == CLEAN_V53_AUTHORITY)
         and v55 in ((), CLEAN_V55_AUTHORITY) and (not v55 or v54 == CLEAN_V54_AUTHORITY)
         and v56 in ((), CLEAN_V56_AUTHORITY) and (not v56 or v55 == CLEAN_V55_AUTHORITY)
         and v57 in ((), CLEAN_V57_AUTHORITY) and (not v57 or v56 == CLEAN_V56_AUTHORITY)
         and v58 in ((), NATIVE_GROUPED_MIXED1024_R2_AUTHORITY) and (not v58 or v57 == CLEAN_V57_AUTHORITY)
         and v59 in ((), CLEAN_V59_AUTHORITY) and (not v59 or v58 == NATIVE_GROUPED_MIXED1024_R2_AUTHORITY)
         and v60 in ((), CLEAN_V60_AUTHORITY) and (not v60 or v59 == CLEAN_V59_AUTHORITY)
         and v61 in ((), CLEAN_V61_AUTHORITY) and (not v61 or v60 == CLEAN_V60_AUTHORITY)
         and v62 in ((), CLEAN_V62_AUTHORITY) and (not v62 or v61 == CLEAN_V61_AUTHORITY),
         "extended exact through standalone product operation policy source authority")
    doc = derive_current_policy(reference_raw, static_raw, observation, material_gate)
    need(doc["counts"]["material"] == (708 if v62 else 707 if v61 else 705 if v60 else 704 if v59 else 702 if v58 else 701 if v57 else 700 if v56 else 697 if v55 else 695 if v54 else 693 if v53 else 688 if v52 else 684 if v51 else 680 if v50 else 678 if v49 else 669 if v48 else 667 if v47 else 665 if v46 else 663 if v45 else 653 if v44 else 649 if v43 else 646 if v42 else 608 if v41 else 604 if v40 else 600 if v39 else 599 if v38 else 598 if v37 else 596 if v36 else 594 if v35 else 592 if v34 else 590 if v33 else 588 if v32 else 581 if v31 else 576 if v30 else 574 if v29 else 568 if v28 else 560 if v27 else 558 if v26 else 556 if v25 else 554 if v24 else 544 if v23 else 539 if v22 else 535 if clean else 530 if cfapi_p1 else 527 if h10c4e_b1 else 522 if h10c4e_a1 else 520 if h10c4d else 513),
         "extended authority geometry")
    return extended_policy(doc)


def receipt_extended_policy(doc):
    """Exact C19/C20/C21 root and the distinct 170+2 receipt-control configuration."""
    counts = doc["counts"]
    geometry = tuple(counts[key] for key in ("material", "sourceRoles", "potentialTU", "headers", "cmakeRoles",
                                             "configuredRows", "configuredTargets", "configuredDistinctTU",
                                             "notConfiguredTU"))
    need(geometry in ((520, 490, 255, 235, 18, 166, 107, 158, 97),
                      (522, 492, 256, 236, 18, 166, 107, 158, 98),
                      (527, 496, 257, 239, 19, 166, 107, 158, 99),
                      (530, 499, 259, 240, 19, 166, 107, 158, 101),
                      (535, 503, 261, 242, 20, 166, 107, 158, 103),
                      (539, 507, 263, 244, 20, 166, 107, 158, 105),
                      (544, 512, 265, 247, 20, 166, 107, 158, 107),
                      (554, 522, 272, 250, 20, 166, 107, 158, 114),
                      (556, 524, 273, 251, 20, 166, 107, 158, 115),
                      (558, 526, 274, 252, 20, 166, 107, 158, 116),
                      (560, 528, 275, 253, 20, 166, 107, 158, 117),
                      (568, 536, 280, 256, 20, 166, 107, 158, 122),
                      (574, 542, 284, 258, 20, 166, 107, 158, 126),
                      (576, 544, 285, 259, 20, 166, 107, 158, 127),
                      (581, 548, 288, 260, 21, 166, 107, 158, 130),
                      (588, 555, 291, 264, 21, 166, 107, 158, 133),
                      (590, 557, 292, 265, 21, 166, 107, 158, 134),
                      (592, 559, 292, 267, 21, 166, 107, 158, 134),
                      (594, 561, 293, 268, 21, 166, 107, 158, 135),
                      (596, 563, 295, 268, 21, 166, 107, 158, 137),
                      (598, 565, 296, 269, 21, 166, 107, 158, 138),
                      (599, 566, 297, 269, 21, 166, 107, 158, 139),
                      (600, 567, 298, 269, 21, 166, 107, 158, 140),
                      (604, 571, 300, 271, 21, 166, 107, 158, 142),
                      (608, 575, 302, 273, 21, 166, 107, 158, 144),
                      (646, 612, 306, 306, 22, 166, 107, 158, 148),
                      (649, 614, 307, 307, 23, 166, 107, 158, 149),
                      (653, 618, 309, 309, 23, 166, 107, 158, 151),
                      (663, 628, 314, 314, 23, 166, 107, 158, 156),
                      (665, 630, 315, 315, 23, 166, 107, 158, 157),
                      (667, 632, 316, 316, 23, 166, 107, 158, 158),
                      (669, 634, 317, 317, 23, 166, 107, 158, 159),
                      (678, 643, 321, 322, 23, 166, 107, 158, 163),
                      (680, 645, 322, 323, 23, 166, 107, 158, 164),
                      (684, 649, 324, 325, 23, 166, 107, 158, 166),
                      (688, 653, 325, 328, 23, 166, 107, 158, 167),
                      (693, 658, 328, 330, 23, 166, 107, 158, 170),
                      (695, 660, 329, 331, 23, 166, 107, 158, 171),
                      (697, 662, 330, 332, 23, 166, 107, 158, 172),
                      (700, 665, 332, 333, 23, 166, 107, 158, 174),
                      (701, 666, 333, 333, 23, 166, 107, 158, 175),
                      (702, 667, 334, 333, 23, 166, 107, 158, 176),
                      (704, 669, 335, 334, 23, 166, 107, 158, 177),
                      (705, 669, 335, 334, 24, 166, 107, 158, 177),
                       (707, 671, 336, 335, 24, 166, 107, 158, 178),
                       (708, 672, 336, 336, 24, 166, 107, 158, 178)), "receipt base geometry")
    roots = [row for row in doc["material"] if row[0] == "CMakeLists.txt"]
    projection = roots in ([["CMakeLists.txt", *PROJECTION_ROOT_PIN]],
                           [["CMakeLists.txt", *GROUPED_OVERWRITE_RETENTION_ROOT_PIN]],
                           [["CMakeLists.txt", *GROUPED_MIXED_ROOT_PIN]])
    need((projection or roots == [["CMakeLists.txt", *RECEIPT_ROOT_PIN]])
         and doc["options"].get(RECEIPT_OPTION) == "OFF"
         and ((projection and doc["options"].get(PROJECTION_OPTION) == "OFF" and geometry[0] in (530, 535, 539, 544, 554, 556, 558, 560, 568, 574, 576, 581, 588, 590, 592, 594, 596, 598, 599, 600, 604, 608, 646, 649, 653, 663, 665, 667, 669, 678, 680, 684, 688, 693, 695, 697, 700, 701, 702, 704, 705, 707, 708))
              or (not projection and PROJECTION_OPTION not in doc["options"] and geometry[0] not in (530, 535, 539, 544, 554, 556, 558, 560, 568, 574, 576, 581, 588, 590, 592, 594, 596, 598, 599, 600, 604, 608, 646, 649, 653, 663, 665, 667, 669, 678, 680, 684, 688, 693, 695, 697, 700, 701, 702, 704, 705, 707, 708))),
         "receipt exact root option authority")
    need((geometry[0] in (702, 704, 705, 707, 708)) == (roots == [["CMakeLists.txt", *GROUPED_MIXED_ROOT_PIN]]),
         "receipt exact grouped mixed root")
    extended = extended_policy(doc)
    options = dict(extended["options"])
    need(options[RECEIPT_OPTION] == "OFF", "receipt prior option OFF")
    census = {row[0]: row[1] for row in extended["sourceCensus"]}
    enrolled = {row[0] for row in extended["material"]}
    base = extended["configured"]
    sources, targets, objects = ({row[index] for row in base} for index in (1, 0, 3))
    need(len(base) == len(objects) == 170 and len(sources) == 162 and len(targets) == 111,
         "receipt exact preceding rows")
    additions = [[target, path, language, obj, list(flags)]
                 for target, path, language, obj, flags in RECEIPT_CONFIGURED]
    need(len(additions) == len({row[1] for row in additions}) == len({row[0] for row in additions}) ==
         len({row[3] for row in additions}) == 2 and
         all(path in enrolled and census.get(path) == "potential-TU" and
             path not in sources and target not in targets and obj not in objects
             for target, path, _, obj, _ in additions), "receipt exact new sources")
    options[RECEIPT_OPTION] = "ON"
    new_counts = {**extended["counts"], "configuredRows": 172, "configuredTargets": 113,
                  "configuredDistinctTU": 164, "notConfiguredTU": geometry[-1] - 6}
    return {**extended, "options": options, "configured": sorted(base + additions), "counts": new_counts}


def derive_receipt_extended_current_policy(reference_raw, static_raw, observation, material_gate):
    static = material_gate.decode_static(static_raw)
    need(tuple(tuple(row) for row in static["configuration"].get("h10_stage_c4c_additions", []))
         == H10_STAGE_C4C_AUTHORITY and
         tuple(tuple(row) for row in static["configuration"].get("h10_stage_c4d_additions", []))
         == H10_STAGE_C4D_AUTHORITY, "receipt exact preceding C19 authority")
    h10c4e_a1 = tuple(tuple(row) for row in static["configuration"].get("h10_stage_c4e_a1_additions", []))
    h10c4e_b1 = tuple(tuple(row) for row in static["configuration"].get("h10_stage_c4e_b1_additions", []))
    cfapi_p1 = tuple(tuple(row) for row in static["configuration"].get("cfapi_p1_additions", []))
    clean = tuple(tuple(row) for row in static["configuration"].get("clean_generation_additions", []))
    v22 = clean_v22_authority(static)
    v23 = clean_v23_authority(static)
    v24 = clean_v24_authority(static)
    v25 = store_feature_policy_authority(static)
    v26 = clean_cfapi_emit_authority(static)
    v27 = clean_persistent_vault_authority(static)
    v28 = clean_native_bridge_authority(static)
    v29 = clean_v29_authority(static)
    v30 = clean_v30_authority(static)
    v31 = clean_v31_authority(static)
    v32 = clean_v32_authority(static)
    v33 = clean_v33_authority(static)
    v34 = clean_v34_authority(static)
    v35 = clean_v35_authority(static)
    v36 = clean_v36_authority(static)
    v37 = clean_v37_authority(static)
    v38 = clean_v38_authority(static)
    v39 = clean_v39_authority(static)
    v40 = clean_v40_authority(static)
    v41 = clean_v41_authority(static)
    v42 = clean_v42_authority(static)
    v43 = clean_v43_authority(static)
    v44 = clean_v44_authority(static)
    v45 = clean_v45_authority(static)
    v46 = clean_v46_authority(static)
    v47 = clean_v47_authority(static)
    v48 = clean_v48_authority(static)
    v49 = clean_v49_authority(static)
    v50 = clean_v50_authority(static)
    v51 = clean_v51_authority(static)
    v52 = clean_v52_authority(static)
    v53 = clean_v53_authority(static)
    v54 = clean_v54_authority(static)
    v55 = clean_v55_authority(static)
    v56 = clean_v56_authority(static)
    v57 = clean_v57_authority(static)
    v58 = native_grouped_mixed1024_r2_authority(static)
    v59 = clean_v59_authority(static)
    v60 = clean_v60_authority(static)
    v61 = clean_v61_authority(static)
    v62 = clean_v62_authority(static)
    need(h10c4e_a1 in ((), H10_STAGE_C4E_A1_AUTHORITY)
         and h10c4e_b1 in ((), H10_STAGE_C4E_B1_AUTHORITY)
         and (not h10c4e_b1 or h10c4e_a1 == H10_STAGE_C4E_A1_AUTHORITY)
         and cfapi_p1 in ((), CFAPI_P1_AUTHORITY)
         and (not cfapi_p1 or h10c4e_b1 == H10_STAGE_C4E_B1_AUTHORITY)
         and clean in ((), CLEAN_GENERATION_AUTHORITY) and (not clean or cfapi_p1 == CFAPI_P1_AUTHORITY)
         and v22 in ((), CLEAN_V22_AUTHORITY) and (not v22 or clean == CLEAN_GENERATION_AUTHORITY)
         and v23 in ((), CLEAN_V23_AUTHORITY) and (not v23 or v22 == CLEAN_V22_AUTHORITY)
         and v24 in ((), CLEAN_V24_AUTHORITY) and (not v24 or v23 == CLEAN_V23_AUTHORITY)
         and v25 in ((), STORE_FEATURE_POLICY_AUTHORITY) and (not v25 or v24 == CLEAN_V24_AUTHORITY)
         and v26 in ((), CLEAN_CFAPI_EMIT_AUTHORITY) and (not v26 or v25 == STORE_FEATURE_POLICY_AUTHORITY)
         and v27 in ((), CLEAN_PERSISTENT_VAULT_AUTHORITY) and (not v27 or v26 == CLEAN_CFAPI_EMIT_AUTHORITY)
         and v28 in ((), CLEAN_NATIVE_BRIDGE_AUTHORITY) and (not v28 or v27 == CLEAN_PERSISTENT_VAULT_AUTHORITY)
         and v29 in ((), CLEAN_V29_AUTHORITY) and (not v29 or v28 == CLEAN_NATIVE_BRIDGE_AUTHORITY)
         and v30 in ((), CLEAN_DIRTY_WRITEBACK_JOURNAL_AUTHORITY) and (not v30 or v29 == CLEAN_V29_AUTHORITY)
         and v31 in ((), CLEAN_PRODUCT_SEED_AUTHORITY) and (not v31 or v30 == CLEAN_DIRTY_WRITEBACK_JOURNAL_AUTHORITY)
         and v32 in ((), CLEAN_BOUNDED_COMPRESSION_RESEARCH_AUTHORITY) and (not v32 or v31 == CLEAN_PRODUCT_SEED_AUTHORITY)
         and v33 in ((), CLEAN_COMMITTED_READONLY_SNAPSHOT_AUTHORITY) and (not v33 or v32 == CLEAN_BOUNDED_COMPRESSION_RESEARCH_AUTHORITY)
         and v34 in ((), CLEAN_NATIVE_SNAPSHOT_REGRESSION_AUTHORITY) and (not v34 or v33 == CLEAN_COMMITTED_READONLY_SNAPSHOT_AUTHORITY)
         and v35 in ((), CLEAN_NATIVE_CANCEL_MODEL_AUTHORITY) and (not v35 or v34 == CLEAN_NATIVE_SNAPSHOT_REGRESSION_AUTHORITY)
         and v36 in ((), CLEAN_NATIVE_SNAPSHOT_COMBINED_AUTHORITY) and (not v36 or v35 == CLEAN_NATIVE_CANCEL_MODEL_AUTHORITY)
         and v37 in ((), CLEAN_STORE_PROVIDER_OWNER_AUTHORITY) and (not v37 or v36 == CLEAN_NATIVE_SNAPSHOT_COMBINED_AUTHORITY)
         and v38 in ((), CLEAN_NATIVE_CALLER_TOKEN_METADATA_AUTHORITY) and (not v38 or v37 == CLEAN_STORE_PROVIDER_OWNER_AUTHORITY)
         and v39 in ((), CLEAN_PRODUCT_WINDOWS_CLI_AUTHORITY) and (not v39 or v38 == CLEAN_NATIVE_CALLER_TOKEN_METADATA_AUTHORITY)
         and v40 in ((), CLEAN_NATIVE_CANCEL_FIXTURE_AUTHORITY) and (not v40 or v39 == CLEAN_PRODUCT_WINDOWS_CLI_AUTHORITY)
         and v41 in ((), CLEAN_PRODUCT_P1_RUNTIME_MODELS_AUTHORITY) and (not v41 or v40 == CLEAN_NATIVE_CANCEL_FIXTURE_AUTHORITY)
         and v42 in ((), CLEAN_COMMON_CPU_BLOCK_AUTHORITY) and (not v42 or v41 == CLEAN_PRODUCT_P1_RUNTIME_MODELS_AUTHORITY)
         and v43 in ((), CLEAN_FS_FIXED16_GROUPING_AUTHORITY) and (not v43 or v42 == CLEAN_COMMON_CPU_BLOCK_AUTHORITY)
         and v44 in ((), CLEAN_PRODUCT_P1_READY_GO_TEST_AUTHORITY) and (not v44 or v43 == CLEAN_FS_FIXED16_GROUPING_AUTHORITY)
         and v45 in ((), CLEAN_PRODUCT_P1_PARENT_CAPTURE_COMPILE_AUTHORITY) and (not v45 or v44 == CLEAN_PRODUCT_P1_READY_GO_TEST_AUTHORITY)
         and v46 in ((), CLEAN_PRODUCT_P1_CLEAN_FILE_UI_FIXTURE_AUTHORITY) and (not v46 or v45 == CLEAN_PRODUCT_P1_PARENT_CAPTURE_COMPILE_AUTHORITY)
         and v47 in ((), CLEAN_PRODUCT_P1_CLEAN_FILE_UI_RECEIPT_BRIDGE_AUTHORITY) and (not v47 or v46 == CLEAN_PRODUCT_P1_CLEAN_FILE_UI_FIXTURE_AUTHORITY)
         and v48 in ((), CLEAN_FS_FIXED16_COW_REUSE_AUTHORITY) and (not v48 or v47 == CLEAN_PRODUCT_P1_CLEAN_FILE_UI_RECEIPT_BRIDGE_AUTHORITY)
         and v49 in ((), CLEAN_PRODUCT_P1_BORROW_NO_CHILD_AUTHORITY) and (not v49 or v48 == CLEAN_FS_FIXED16_COW_REUSE_AUTHORITY)
         and v50 in ((), CLEAN_PRODUCT_P1_FILE_CONFIRMATION_AUTHORITY) and (not v50 or (v49 == CLEAN_PRODUCT_P1_BORROW_NO_CHILD_AUTHORITY and v47 == CLEAN_PRODUCT_P1_CLEAN_FILE_UI_RECEIPT_BRIDGE_AUTHORITY))
         and v51 in ((), CLEAN_PRODUCT_P1_FAKE_PUBLICATION_MODELS_AUTHORITY) and (not v51 or v50 == CLEAN_PRODUCT_P1_FILE_CONFIRMATION_AUTHORITY)
         and v52 in ((), CLEAN_PRODUCT_P1_CFAPI_LOCAL_PROJECTION_R0_AUTHORITY) and (not v52 or v51 == CLEAN_PRODUCT_P1_FAKE_PUBLICATION_MODELS_AUTHORITY)
         and v53 in ((), CLEAN_V53_AUTHORITY) and (not v53 or v52 == CLEAN_PRODUCT_P1_CFAPI_LOCAL_PROJECTION_R0_AUTHORITY)
         and v54 in ((), CLEAN_V54_AUTHORITY) and (not v54 or v53 == CLEAN_V53_AUTHORITY)
         and v55 in ((), CLEAN_V55_AUTHORITY) and (not v55 or v54 == CLEAN_V54_AUTHORITY)
         and v56 in ((), CLEAN_V56_AUTHORITY) and (not v56 or v55 == CLEAN_V55_AUTHORITY)
         and v57 in ((), CLEAN_V57_AUTHORITY) and (not v57 or v56 == CLEAN_V56_AUTHORITY)
         and v58 in ((), NATIVE_GROUPED_MIXED1024_R2_AUTHORITY) and (not v58 or v57 == CLEAN_V57_AUTHORITY)
         and v59 in ((), CLEAN_V59_AUTHORITY) and (not v59 or v58 == NATIVE_GROUPED_MIXED1024_R2_AUTHORITY)
         and v60 in ((), CLEAN_V60_AUTHORITY) and (not v60 or v59 == CLEAN_V59_AUTHORITY)
         and v61 in ((), CLEAN_V61_AUTHORITY) and (not v61 or v60 == CLEAN_V60_AUTHORITY)
         and v62 in ((), CLEAN_V62_AUTHORITY) and (not v62 or v61 == CLEAN_V61_AUTHORITY),
         "receipt exact through standalone product operation policy source authority")
    doc = derive_current_policy(reference_raw, static_raw, observation, material_gate)
    need(doc["counts"]["material"] == (708 if v62 else 707 if v61 else 705 if v60 else 704 if v59 else 702 if v58 else 701 if v57 else 700 if v56 else 697 if v55 else 695 if v54 else 693 if v53 else 688 if v52 else 684 if v51 else 680 if v50 else 678 if v49 else 669 if v48 else 667 if v47 else 665 if v46 else 663 if v45 else 653 if v44 else 649 if v43 else 646 if v42 else 608 if v41 else 604 if v40 else 600 if v39 else 599 if v38 else 598 if v37 else 596 if v36 else 594 if v35 else 592 if v34 else 590 if v33 else 588 if v32 else 581 if v31 else 576 if v30 else 574 if v29 else 568 if v28 else 560 if v27 else 558 if v26 else 556 if v25 else 554 if v24 else 544 if v23 else 539 if v22 else 535 if clean else 530 if cfapi_p1 else 527 if h10c4e_b1 else 522 if h10c4e_a1 else 520), "receipt authority geometry")
    need(receipt_root_observed(observation["bodies"]), "receipt exact current root body")
    return receipt_extended_policy(doc)


def verify_configured(capture, policy, cache, source_material):
    """Historical fixed v1 controls only; current hosted actors use the separate gate."""
    return _verify_configured(capture, load_policy(policy), cache, source_material)


def verify_current_configured(capture, reference_raw, static_raw, observation, material_gate, cache):
    """Current immutable source and exact historical graph plus separately enrolled additions."""
    return _verify_current_profile(capture, reference_raw, static_raw, observation, material_gate, cache, False)


def verify_extended_current_configured(capture, reference_raw, static_raw, observation, material_gate, cache):
    """Separate exact four-option configuration; no change to the default graph or execution."""
    return _verify_current_profile(capture, reference_raw, static_raw, observation, material_gate, cache, True)


def verify_receipt_extended_current_configured(capture, reference_raw, static_raw, observation, material_gate, cache):
    """Distinct C19 four preceding options plus one new option, 172 rows."""
    return _verify_current_profile(capture, reference_raw, static_raw, observation, material_gate, cache,
                                   False, receipts=True)


def _verify_current_profile(capture, reference_raw, static_raw, observation, material_gate, cache, extended,
                            *, receipts=False):
    doc = derive_current_policy(reference_raw, static_raw, observation, material_gate)
    static = material_gate.decode_static(static_raw)
    standalone = tuple(tuple(row) for row in static["configuration"].get("standalone_additions", []))
    worker_transport = tuple(static["configuration"].get("worker_transport_header_additions", []))
    aead = tuple(tuple(row) for row in static["configuration"].get("aead_structural_additions", []))
    bridge = tuple(static["configuration"].get("bridge_header_additions", []))
    h10 = tuple(tuple(row) for row in static["configuration"].get("h10_stage_a_additions", []))
    h10b = tuple(tuple(row) for row in static["configuration"].get("h10_stage_b1_additions", []))
    h10b2 = tuple(tuple(row) for row in static["configuration"].get("h10_stage_b2_additions", []))
    h10c1 = tuple(tuple(row) for row in static["configuration"].get("h10_stage_c1_additions", []))
    h10c2 = tuple(tuple(row) for row in static["configuration"].get("h10_stage_c2_additions", []))
    h10c3 = tuple(tuple(row) for row in static["configuration"].get("h10_stage_c3_additions", []))
    h10c4b = tuple(tuple(row) for row in static["configuration"].get("h10_stage_c4b_additions", []))
    h10c4c = tuple(tuple(row) for row in static["configuration"].get("h10_stage_c4c_additions", []))
    h10c4d = tuple(tuple(row) for row in static["configuration"].get("h10_stage_c4d_additions", []))
    h10c4e_a1 = tuple(tuple(row) for row in static["configuration"].get("h10_stage_c4e_a1_additions", []))
    h10c4e_b1 = tuple(tuple(row) for row in static["configuration"].get("h10_stage_c4e_b1_additions", []))
    cfapi_p1 = tuple(tuple(row) for row in static["configuration"].get("cfapi_p1_additions", []))
    clean = tuple(tuple(row) for row in static["configuration"].get("clean_generation_additions", []))
    v22 = clean_v22_authority(static)
    v23 = clean_v23_authority(static)
    v24 = clean_v24_authority(static)
    v25 = store_feature_policy_authority(static)
    v26 = clean_cfapi_emit_authority(static)
    v27 = clean_persistent_vault_authority(static)
    v28 = clean_native_bridge_authority(static)
    v29 = clean_v29_authority(static)
    v30 = clean_v30_authority(static)
    v31 = clean_v31_authority(static)
    v32 = clean_v32_authority(static)
    v33 = clean_v33_authority(static)
    v34 = clean_v34_authority(static)
    v35 = clean_v35_authority(static)
    v36 = clean_v36_authority(static)
    v37 = clean_v37_authority(static)
    v38 = clean_v38_authority(static)
    v39 = clean_v39_authority(static)
    v40 = clean_v40_authority(static)
    v41 = clean_v41_authority(static)
    v42 = clean_v42_authority(static)
    v43 = clean_v43_authority(static)
    v44 = clean_v44_authority(static)
    v45 = clean_v45_authority(static)
    v46 = clean_v46_authority(static)
    v47 = clean_v47_authority(static)
    v48 = clean_v48_authority(static)
    v49 = clean_v49_authority(static)
    v50 = clean_v50_authority(static)
    v51 = clean_v51_authority(static)
    v52 = clean_v52_authority(static)
    v53 = clean_v53_authority(static)
    v54 = clean_v54_authority(static)
    v55 = clean_v55_authority(static)
    v56 = clean_v56_authority(static)
    v57 = clean_v57_authority(static)
    v58 = native_grouped_mixed1024_r2_authority(static)
    v59 = clean_v59_authority(static)
    v60 = clean_v60_authority(static)
    v61 = clean_v61_authority(static)
    v62 = clean_v62_authority(static)
    return _verify_configured(capture, doc, cache, observation["bodies"], standalone, worker_transport,
                              aead, bridge, h10, h10b, h10b2, h10c1, h10c2, h10c3, h10c4b, h10c4c,
                              h10c4d, h10c4e_a1, h10c4e_b1, cfapi_p1, clean, v22, v23, v24, v25, v26, v27, v28, v29, v30, v31, v32, v33, v34, v35, v36, v37, v38, v39, v40, v41, v42, v43, v44, v45, v46, v47, v48, v49, v50, v51, v52, v53, v54, v55, v56, v57, v58, v59, v60, v61, v62, extended=extended, receipts=receipts)


def _verify_configured(capture, doc, cache, source_material, standalone_authority=(), worker_transport_authority=(),
                       aead_authority=(), bridge_authority=(), h10_authority=(), h10b_authority=(),
                       h10b2_authority=(), h10c1_authority=(), h10c2_authority=(), h10c3_authority=(),
                       h10c4b_authority=(), h10c4c_authority=(), h10c4d_authority=(), h10c4e_a1_authority=(),
                       h10c4e_b1_authority=(), cfapi_p1_authority=(), clean_authority=(), v22_authority=(), v23_authority=(), v24_authority=(), v25_authority=(), v26_authority=(), v27_authority=(), v28_authority=(), v29_authority=(), v30_authority=(), v31_authority=(), v32_authority=(), v33_authority=(), v34_authority=(), v35_authority=(), v36_authority=(), v37_authority=(), v38_authority=(), v39_authority=(), v40_authority=(), v41_authority=(), v42_authority=(), v43_authority=(), v44_authority=(), v45_authority=(), v46_authority=(), v47_authority=(), v48_authority=(), v49_authority=(), v50_authority=(), v51_authority=(), v52_authority=(), v53_authority=(), v54_authority=(), v55_authority=(), v56_authority=(), v57_authority=(), v58_authority=(), v59_authority=(), v60_authority=(), v61_authority=(), v62_authority=(),
                       *, extended=False, receipts=False):
    """Only compose the already qualified configuration/source proof.
    No report, compiler execution, dependency traversal, or clean inference.
    """
    counts = doc["counts"]
    configured_rows = counts["configuredRows"]
    configured_tu = counts["configuredDistinctTU"]
    configured_targets = counts["configuredTargets"]
    need(standalone_authority in ((), STANDALONE_AUTHORITY), "exact standalone material authority")
    need(worker_transport_authority in ((), WORKER_TRANSPORT_HEADER_AUTHORITY)
         and (not worker_transport_authority or standalone_authority == STANDALONE_AUTHORITY),
         "exact worker transport header authority")
    need(aead_authority in ((), AEAD_STRUCTURAL_AUTHORITY)
         and (not aead_authority or (standalone_authority == STANDALONE_AUTHORITY
                                     and worker_transport_authority == WORKER_TRANSPORT_HEADER_AUTHORITY)),
         "exact AEAD structural material authority")
    need(bridge_authority in ((), BRIDGE_HEADER_AUTHORITY)
         and (not bridge_authority or (standalone_authority == STANDALONE_AUTHORITY
                                      and worker_transport_authority == WORKER_TRANSPORT_HEADER_AUTHORITY
                                      and aead_authority == AEAD_STRUCTURAL_AUTHORITY)),
         "exact bridge header material authority")
    need(h10_authority in ((), H10_STAGE_A_AUTHORITY)
         and (not h10_authority or (standalone_authority == STANDALONE_AUTHORITY
                                   and worker_transport_authority == WORKER_TRANSPORT_HEADER_AUTHORITY
                                   and aead_authority == AEAD_STRUCTURAL_AUTHORITY
                                   and bridge_authority == BRIDGE_HEADER_AUTHORITY)),
         "exact H10 stage A material authority")
    need(h10b_authority in ((), H10_STAGE_B1_AUTHORITY)
         and (not h10b_authority or (standalone_authority == STANDALONE_AUTHORITY
                                    and worker_transport_authority == WORKER_TRANSPORT_HEADER_AUTHORITY
                                    and aead_authority == AEAD_STRUCTURAL_AUTHORITY
                                    and bridge_authority == BRIDGE_HEADER_AUTHORITY
                                    and h10_authority == H10_STAGE_A_AUTHORITY)),
         "exact H10 stage B1 material authority")
    need(h10b2_authority in ((), H10_STAGE_B2_AUTHORITY)
         and (not h10b2_authority or (standalone_authority == STANDALONE_AUTHORITY
                                     and worker_transport_authority == WORKER_TRANSPORT_HEADER_AUTHORITY
                                     and aead_authority == AEAD_STRUCTURAL_AUTHORITY
                                     and bridge_authority == BRIDGE_HEADER_AUTHORITY
                                     and h10_authority == H10_STAGE_A_AUTHORITY
                                     and h10b_authority == H10_STAGE_B1_AUTHORITY)),
         "exact H10 stage B2 material authority")
    need(h10c1_authority in ((), H10_STAGE_C1_AUTHORITY)
         and (not h10c1_authority or (standalone_authority == STANDALONE_AUTHORITY
                                     and worker_transport_authority == WORKER_TRANSPORT_HEADER_AUTHORITY
                                     and aead_authority == AEAD_STRUCTURAL_AUTHORITY
                                     and bridge_authority == BRIDGE_HEADER_AUTHORITY
                                     and h10_authority == H10_STAGE_A_AUTHORITY
                                     and h10b_authority == H10_STAGE_B1_AUTHORITY
                                     and h10b2_authority == H10_STAGE_B2_AUTHORITY)),
         "exact H10 stage C1 material authority")
    need(h10c2_authority in ((), H10_STAGE_C2_AUTHORITY)
         and (not h10c2_authority or (standalone_authority == STANDALONE_AUTHORITY
                                     and worker_transport_authority == WORKER_TRANSPORT_HEADER_AUTHORITY
                                     and aead_authority == AEAD_STRUCTURAL_AUTHORITY
                                     and bridge_authority == BRIDGE_HEADER_AUTHORITY
                                     and h10_authority == H10_STAGE_A_AUTHORITY
                                     and h10b_authority == H10_STAGE_B1_AUTHORITY
                                     and h10b2_authority == H10_STAGE_B2_AUTHORITY
                                     and h10c1_authority == H10_STAGE_C1_AUTHORITY)),
         "exact H10 stage C2 material authority")
    need(h10c3_authority in ((), H10_STAGE_C3_AUTHORITY)
         and (not h10c3_authority or (standalone_authority == STANDALONE_AUTHORITY
                                     and worker_transport_authority == WORKER_TRANSPORT_HEADER_AUTHORITY
                                     and aead_authority == AEAD_STRUCTURAL_AUTHORITY
                                     and bridge_authority == BRIDGE_HEADER_AUTHORITY
                                     and h10_authority == H10_STAGE_A_AUTHORITY
                                     and h10b_authority == H10_STAGE_B1_AUTHORITY
                                     and h10b2_authority == H10_STAGE_B2_AUTHORITY
                                     and h10c1_authority == H10_STAGE_C1_AUTHORITY
                                     and h10c2_authority == H10_STAGE_C2_AUTHORITY)),
         "exact H10 stage C3 material authority")
    need(h10c4b_authority in ((), H10_STAGE_C4B_AUTHORITY)
         and (not h10c4b_authority or (standalone_authority == STANDALONE_AUTHORITY
                                      and worker_transport_authority == WORKER_TRANSPORT_HEADER_AUTHORITY
                                      and aead_authority == AEAD_STRUCTURAL_AUTHORITY
                                      and bridge_authority == BRIDGE_HEADER_AUTHORITY
                                      and h10_authority == H10_STAGE_A_AUTHORITY
                                      and h10b_authority == H10_STAGE_B1_AUTHORITY
                                      and h10b2_authority == H10_STAGE_B2_AUTHORITY
                                      and h10c1_authority == H10_STAGE_C1_AUTHORITY
                                      and h10c2_authority == H10_STAGE_C2_AUTHORITY
                                      and h10c3_authority == H10_STAGE_C3_AUTHORITY)),
         "exact H10 stage C4b material authority")
    need(h10c4c_authority in ((), H10_STAGE_C4C_AUTHORITY)
         and (not h10c4c_authority or (standalone_authority == STANDALONE_AUTHORITY
                                      and worker_transport_authority == WORKER_TRANSPORT_HEADER_AUTHORITY
                                      and aead_authority == AEAD_STRUCTURAL_AUTHORITY
                                      and bridge_authority == BRIDGE_HEADER_AUTHORITY
                                      and h10_authority == H10_STAGE_A_AUTHORITY
                                      and h10b_authority == H10_STAGE_B1_AUTHORITY
                                      and h10b2_authority == H10_STAGE_B2_AUTHORITY
                                      and h10c1_authority == H10_STAGE_C1_AUTHORITY
                                      and h10c2_authority == H10_STAGE_C2_AUTHORITY
                                      and h10c3_authority == H10_STAGE_C3_AUTHORITY
                                      and h10c4b_authority == H10_STAGE_C4B_AUTHORITY)),
         "exact H10 stage C4c material authority")
    need(h10c4d_authority in ((), H10_STAGE_C4D_AUTHORITY)
         and (not h10c4d_authority or (standalone_authority == STANDALONE_AUTHORITY
                                      and worker_transport_authority == WORKER_TRANSPORT_HEADER_AUTHORITY
                                      and aead_authority == AEAD_STRUCTURAL_AUTHORITY
                                      and bridge_authority == BRIDGE_HEADER_AUTHORITY
                                      and h10_authority == H10_STAGE_A_AUTHORITY
                                      and h10b_authority == H10_STAGE_B1_AUTHORITY
                                      and h10b2_authority == H10_STAGE_B2_AUTHORITY
                                      and h10c1_authority == H10_STAGE_C1_AUTHORITY
                                      and h10c2_authority == H10_STAGE_C2_AUTHORITY
                                      and h10c3_authority == H10_STAGE_C3_AUTHORITY
                                      and h10c4b_authority == H10_STAGE_C4B_AUTHORITY
                                      and h10c4c_authority == H10_STAGE_C4C_AUTHORITY)),
         "exact H10 stage C4d material authority")
    need(h10c4e_a1_authority in ((), H10_STAGE_C4E_A1_AUTHORITY)
         and (not h10c4e_a1_authority or (standalone_authority == STANDALONE_AUTHORITY
                                      and worker_transport_authority == WORKER_TRANSPORT_HEADER_AUTHORITY
                                      and aead_authority == AEAD_STRUCTURAL_AUTHORITY
                                      and bridge_authority == BRIDGE_HEADER_AUTHORITY
                                      and h10_authority == H10_STAGE_A_AUTHORITY
                                      and h10b_authority == H10_STAGE_B1_AUTHORITY
                                      and h10b2_authority == H10_STAGE_B2_AUTHORITY
                                      and h10c1_authority == H10_STAGE_C1_AUTHORITY
                                      and h10c2_authority == H10_STAGE_C2_AUTHORITY
                                      and h10c3_authority == H10_STAGE_C3_AUTHORITY
                                      and h10c4b_authority == H10_STAGE_C4B_AUTHORITY
                                      and h10c4c_authority == H10_STAGE_C4C_AUTHORITY
                                      and h10c4d_authority == H10_STAGE_C4D_AUTHORITY)),
         "exact H10 stage C4e A1 material authority")
    need(h10c4e_b1_authority in ((), H10_STAGE_C4E_B1_AUTHORITY)
         and (not h10c4e_b1_authority or (standalone_authority == STANDALONE_AUTHORITY
                                      and worker_transport_authority == WORKER_TRANSPORT_HEADER_AUTHORITY
                                      and aead_authority == AEAD_STRUCTURAL_AUTHORITY
                                      and bridge_authority == BRIDGE_HEADER_AUTHORITY
                                      and h10_authority == H10_STAGE_A_AUTHORITY
                                      and h10b_authority == H10_STAGE_B1_AUTHORITY
                                      and h10b2_authority == H10_STAGE_B2_AUTHORITY
                                      and h10c1_authority == H10_STAGE_C1_AUTHORITY
                                      and h10c2_authority == H10_STAGE_C2_AUTHORITY
                                      and h10c3_authority == H10_STAGE_C3_AUTHORITY
                                      and h10c4b_authority == H10_STAGE_C4B_AUTHORITY
                                      and h10c4c_authority == H10_STAGE_C4C_AUTHORITY
                                      and h10c4d_authority == H10_STAGE_C4D_AUTHORITY
                                       and h10c4e_a1_authority == H10_STAGE_C4E_A1_AUTHORITY)),
         "exact H10 stage C4e B1 material authority")
    need(cfapi_p1_authority in ((), CFAPI_P1_AUTHORITY)
         and (not cfapi_p1_authority or h10c4e_b1_authority == H10_STAGE_C4E_B1_AUTHORITY),
         "exact CFAPI P1 material authority")
    need(clean_authority in ((), CLEAN_GENERATION_AUTHORITY)
         and (not clean_authority or cfapi_p1_authority == CFAPI_P1_AUTHORITY),
         "exact independent clean generation material authority")
    need(v22_authority in ((), CLEAN_V22_AUTHORITY)
         and (not v22_authority or clean_authority == CLEAN_GENERATION_AUTHORITY),
         "exact independent paired clean recovery and range material authority")
    need(v23_authority in ((), CLEAN_V23_AUTHORITY)
         and (not v23_authority or v22_authority == CLEAN_V22_AUTHORITY),
         "exact independent paired clean cold reopen and ticket material authority")
    need(v24_authority in ((), CLEAN_V24_AUTHORITY)
         and (not v24_authority or v23_authority == CLEAN_V23_AUTHORITY),
         "exact combined clean native transport, vault and request ledger material authority")
    need(v25_authority in ((), STORE_FEATURE_POLICY_AUTHORITY)
         and (not v25_authority or v24_authority == CLEAN_V24_AUTHORITY),
         "exact independent Store feature policy material authority")
    need(v26_authority in ((), CLEAN_CFAPI_EMIT_AUTHORITY)
         and (not v26_authority or v25_authority == STORE_FEATURE_POLICY_AUTHORITY),
         "exact independent clean CFAPI emit material authority")
    need(v27_authority in ((), CLEAN_PERSISTENT_VAULT_AUTHORITY)
         and (not v27_authority or v26_authority == CLEAN_CFAPI_EMIT_AUTHORITY),
         "exact independent clean persistent vault material authority")
    need(v28_authority in ((), CLEAN_NATIVE_BRIDGE_AUTHORITY)
         and (not v28_authority or v27_authority == CLEAN_PERSISTENT_VAULT_AUTHORITY),
         "exact paired clean native continuation and emit claim bridge material authority")
    need(v29_authority in ((), CLEAN_V29_AUTHORITY)
         and (not v29_authority or v28_authority == CLEAN_NATIVE_BRIDGE_AUTHORITY),
         "exact combined clean local capacity and native persistent metadata material authority")
    need(v30_authority in ((), CLEAN_DIRTY_WRITEBACK_JOURNAL_AUTHORITY)
         and (not v30_authority or v29_authority == CLEAN_V29_AUTHORITY),
         "exact independent dirty writeback journal material authority")
    need(v31_authority in ((), CLEAN_PRODUCT_SEED_AUTHORITY)
         and (not v31_authority or v30_authority == CLEAN_DIRTY_WRITEBACK_JOURNAL_AUTHORITY),
         "exact independent clean product seed material authority")
    need(v32_authority in ((), CLEAN_BOUNDED_COMPRESSION_RESEARCH_AUTHORITY)
         and (not v32_authority or v31_authority == CLEAN_PRODUCT_SEED_AUTHORITY),
         "exact independent bounded compression research material authority")
    need(v33_authority in ((), CLEAN_COMMITTED_READONLY_SNAPSHOT_AUTHORITY)
         and (not v33_authority or v32_authority == CLEAN_BOUNDED_COMPRESSION_RESEARCH_AUTHORITY),
         "exact independent committed read-only snapshot material authority")
    need(v34_authority in ((), CLEAN_NATIVE_SNAPSHOT_REGRESSION_AUTHORITY)
         and (not v34_authority or v33_authority == CLEAN_COMMITTED_READONLY_SNAPSHOT_AUTHORITY),
         "exact independent native snapshot regression material authority")
    need(v35_authority in ((), CLEAN_NATIVE_CANCEL_MODEL_AUTHORITY)
         and (not v35_authority or v34_authority == CLEAN_NATIVE_SNAPSHOT_REGRESSION_AUTHORITY),
         "exact independent portable native cancel model material authority")
    need(v36_authority in ((), CLEAN_NATIVE_SNAPSHOT_COMBINED_AUTHORITY)
         and (not v36_authority or v35_authority == CLEAN_NATIVE_CANCEL_MODEL_AUTHORITY),
         "exact independent native snapshot combined material authority")
    need(v37_authority in ((), CLEAN_STORE_PROVIDER_OWNER_AUTHORITY)
         and (not v37_authority or v36_authority == CLEAN_NATIVE_SNAPSHOT_COMBINED_AUTHORITY),
         "exact independent Store provider owner material authority")
    need(v38_authority in ((), CLEAN_NATIVE_CALLER_TOKEN_METADATA_AUTHORITY)
         and (not v38_authority or v37_authority == CLEAN_STORE_PROVIDER_OWNER_AUTHORITY),
         "exact independent native caller token metadata material authority")
    need(v39_authority in ((), CLEAN_PRODUCT_WINDOWS_CLI_AUTHORITY)
         and (not v39_authority or v38_authority == CLEAN_NATIVE_CALLER_TOKEN_METADATA_AUTHORITY),
         "exact independent clean Windows product CLI material authority")
    need(v40_authority in ((), CLEAN_NATIVE_CANCEL_FIXTURE_AUTHORITY)
         and (not v40_authority or v39_authority == CLEAN_PRODUCT_WINDOWS_CLI_AUTHORITY),
         "exact independent native cancellation fixture material authority")
    need(v41_authority in ((), CLEAN_PRODUCT_P1_RUNTIME_MODELS_AUTHORITY)
         and (not v41_authority or v40_authority == CLEAN_NATIVE_CANCEL_FIXTURE_AUTHORITY),
         "exact independent P1 runtime model material authority")
    need(v42_authority in ((), CLEAN_COMMON_CPU_BLOCK_AUTHORITY)
         and (not v42_authority or v41_authority == CLEAN_PRODUCT_P1_RUNTIME_MODELS_AUTHORITY),
         "exact independent common CPU block material authority")
    need(v43_authority in ((), CLEAN_FS_FIXED16_GROUPING_AUTHORITY)
         and (not v43_authority or v42_authority == CLEAN_COMMON_CPU_BLOCK_AUTHORITY),
         "exact independent FS fixed16 grouping material authority")
    need(v44_authority in ((), CLEAN_PRODUCT_P1_READY_GO_TEST_AUTHORITY)
         and (not v44_authority or v43_authority == CLEAN_FS_FIXED16_GROUPING_AUTHORITY),
         "exact independent P1 READY/GO test-only material authority")
    need(v45_authority in ((), CLEAN_PRODUCT_P1_PARENT_CAPTURE_COMPILE_AUTHORITY)
         and (not v45_authority or v44_authority == CLEAN_PRODUCT_P1_READY_GO_TEST_AUTHORITY),
         "exact independent P1 parent/capture compile-only material authority")
    need(v46_authority in ((), CLEAN_PRODUCT_P1_CLEAN_FILE_UI_FIXTURE_AUTHORITY)
         and (not v46_authority or v45_authority == CLEAN_PRODUCT_P1_PARENT_CAPTURE_COMPILE_AUTHORITY),
         "exact independent P1 clean file UI fixture material authority")
    need(v47_authority in ((), CLEAN_PRODUCT_P1_CLEAN_FILE_UI_RECEIPT_BRIDGE_AUTHORITY)
         and (not v47_authority or v46_authority == CLEAN_PRODUCT_P1_CLEAN_FILE_UI_FIXTURE_AUTHORITY),
         "exact independent P1 clean file UI receipt bridge material authority")
    need(v48_authority in ((), CLEAN_FS_FIXED16_COW_REUSE_AUTHORITY)
         and (not v48_authority or v47_authority == CLEAN_PRODUCT_P1_CLEAN_FILE_UI_RECEIPT_BRIDGE_AUTHORITY),
         "exact independent fixed16 COW reuse material authority")
    need(v49_authority in ((), CLEAN_PRODUCT_P1_BORROW_NO_CHILD_AUTHORITY)
         and (not v49_authority or v48_authority == CLEAN_FS_FIXED16_COW_REUSE_AUTHORITY),
         "exact independent P1 borrow-aware no-child material authority")
    need(v50_authority in ((), CLEAN_PRODUCT_P1_FILE_CONFIRMATION_AUTHORITY)
         and (not v50_authority or (v49_authority == CLEAN_PRODUCT_P1_BORROW_NO_CHILD_AUTHORITY and v47_authority == CLEAN_PRODUCT_P1_CLEAN_FILE_UI_RECEIPT_BRIDGE_AUTHORITY)),
         "exact independent P1 file confirmation material authority")
    need(v51_authority in ((), CLEAN_PRODUCT_P1_FAKE_PUBLICATION_MODELS_AUTHORITY)
         and (not v51_authority or v50_authority == CLEAN_PRODUCT_P1_FILE_CONFIRMATION_AUTHORITY),
         "exact independent P1 fake publication models material authority")
    need(v52_authority in ((), CLEAN_PRODUCT_P1_CFAPI_LOCAL_PROJECTION_R0_AUTHORITY)
         and (not v52_authority or v51_authority == CLEAN_PRODUCT_P1_FAKE_PUBLICATION_MODELS_AUTHORITY),
         "exact independent P1 CFAPI local projection material authority")
    need(v53_authority in ((), CLEAN_V53_AUTHORITY)
         and (not v53_authority or v52_authority == CLEAN_PRODUCT_P1_CFAPI_LOCAL_PROJECTION_R0_AUTHORITY),
         "exact combined standalone record-lane and Store entitlement adapter material authority")
    need(v54_authority in ((), CLEAN_V54_AUTHORITY) and (not v54_authority or v53_authority == CLEAN_V53_AUTHORITY),
         "exact standalone product operation policy material authority")
    need(v55_authority in ((), CLEAN_V55_AUTHORITY) and (not v55_authority or v54_authority == CLEAN_V54_AUTHORITY),
         "exact standalone CFAPI failed-completion material authority")
    need(v56_authority in ((), CLEAN_V56_AUTHORITY) and (not v56_authority or v55_authority == CLEAN_V55_AUTHORITY),
         "exact distinct new17 gateway material authority")
    need(v57_authority in ((), CLEAN_V57_AUTHORITY) and (not v57_authority or v56_authority == CLEAN_V56_AUTHORITY),
         "exact tiny new17 gateway entry material authority")
    need(v58_authority in ((), NATIVE_GROUPED_MIXED1024_R2_AUTHORITY)
         and (not v58_authority or v57_authority == CLEAN_V57_AUTHORITY),
         "exact grouped mixed1024 material authority")
    need(v59_authority in ((), CLEAN_V59_AUTHORITY)
         and (not v59_authority or v58_authority == NATIVE_GROUPED_MIXED1024_R2_AUTHORITY),
         "exact dormant portable native UI controller material authority")
    need(v60_authority in ((), CLEAN_V60_AUTHORITY)
         and (not v60_authority or v59_authority == CLEAN_V59_AUTHORITY),
         "exact clean portable QA17 CMake material authority")
    need(v61_authority in ((), CLEAN_V61_AUTHORITY)
         and (not v61_authority or v60_authority == CLEAN_V60_AUTHORITY),
         "exact portable CFAPI detach evidence material authority")
    need(v62_authority in ((), CLEAN_V62_AUTHORITY)
         and (not v62_authority or v61_authority == CLEAN_V61_AUTHORITY),
         "exact portable CFAPI directory path material authority")
    expected_not_configured = (178 if v61_authority else 177 if v59_authority else 176 if v58_authority else 175 if v57_authority else 174 if v56_authority else 172 if v55_authority else 171 if v54_authority else 170 if v53_authority else 167 if v52_authority else 166 if v51_authority else 164 if v50_authority else 163 if v49_authority else 159 if v48_authority else 158 if v47_authority else 157 if v46_authority else 156 if v45_authority else 151 if v44_authority else 149 if v43_authority else 148 if v42_authority else 144 if v41_authority else 142 if v40_authority else 140 if v39_authority else 139 if v38_authority else 138 if v37_authority else 137 if v36_authority else 135 if v35_authority else 134 if v34_authority else 134 if v33_authority else 133 if v32_authority else 130 if v31_authority else 127 if v30_authority else 126 if v29_authority else 122 if v28_authority else 117 if v27_authority else 116 if v26_authority else 115 if v25_authority else 114 if v24_authority else 107 if v23_authority else 105 if v22_authority else 103 if clean_authority else 101 if cfapi_p1_authority else 99 if h10c4e_b1_authority else 98 if h10c4e_a1_authority else 97 if h10c4d_authority else 95 if h10c4b_authority
                               else 93 if h10b2_authority
                               else 92 if h10b_authority else 91 if h10_authority
                               else 90 if aead_authority
                               else 89 if standalone_authority else 88)
    need(configured_rows in (165, 166) and configured_tu == configured_rows - 8
         and configured_targets == 107 and counts["notConfiguredTU"] == expected_not_configured,
         "fixed historical or reviewed provision geometry")
    if standalone_authority:
        conventional = {row[0]: row[1] for row in doc["sourceCensus"]}
        cmake = {row[0] for row in doc["cmakeCensus"]}
        enrolled = {row[0] for row in doc["material"]}
        configured = {row[1] for row in doc["configured"]}
        if v62_authority:
            expected_geometry = (708, 672, 336, 336, 671, 24, 22)
        elif v61_authority:
            expected_geometry = (707, 671, 336, 335, 670, 24, 22)
        elif v60_authority:
            expected_geometry = (705, 669, 335, 334, 668, 24, 22)
        elif v59_authority:
            expected_geometry = (704, 669, 335, 334, 668, 23, 21)
        elif v58_authority:
            expected_geometry = (702, 667, 334, 333, 666, 23, 21)
        elif v57_authority:
            expected_geometry = (701, 666, 333, 333, 665, 23, 21)
        elif v56_authority:
            expected_geometry = (700, 665, 332, 333, 664, 23, 21)
        elif v55_authority:
            expected_geometry = (697, 662, 330, 332, 661, 23, 21)
        elif v54_authority:
            expected_geometry = (695, 660, 329, 331, 659, 23, 21)
        elif v53_authority:
            expected_geometry = (693, 658, 328, 330, 657, 23, 21)
        elif v52_authority:
            expected_geometry = (688, 653, 325, 328, 652, 23, 21)
        elif v51_authority:
            expected_geometry = (684, 649, 324, 325, 648, 23, 21)
        elif v50_authority:
            expected_geometry = (680, 645, 322, 323, 644, 23, 21)
        elif v49_authority:
            expected_geometry = (678, 643, 321, 322, 642, 23, 21)
        elif v48_authority:
            expected_geometry = (669, 634, 317, 317, 633, 23, 21)
        elif v47_authority:
            expected_geometry = (667, 632, 316, 316, 631, 23, 21)
        elif v46_authority:
            expected_geometry = (665, 630, 315, 315, 629, 23, 21)
        elif v45_authority:
            expected_geometry = (663, 628, 314, 314, 627, 23, 21)
        elif v44_authority:
            expected_geometry = (653, 618, 309, 309, 617, 23, 21)
        elif v43_authority:
            expected_geometry = (649, 614, 307, 307, 613, 23, 21)
        elif v42_authority:
            expected_geometry = (646, 612, 306, 306, 611, 22, 20)
        elif v41_authority:
            expected_geometry = (608, 575, 302, 273, 574, 21, 19)
        elif v40_authority:
            expected_geometry = (604, 571, 300, 271, 570, 21, 19)
        elif v39_authority:
            expected_geometry = (600, 567, 298, 269, 566, 21, 19)
        elif v38_authority:
            expected_geometry = (599, 566, 297, 269, 565, 21, 19)
        elif v37_authority:
            expected_geometry = (598, 565, 296, 269, 564, 21, 19)
        elif v36_authority:
            expected_geometry = (596, 563, 295, 268, 562, 21, 19)
        elif v35_authority:
            expected_geometry = (594, 561, 293, 268, 560, 21, 19)
        elif v34_authority:
            expected_geometry = (592, 559, 292, 267, 558, 21, 19)
        elif v33_authority:
            expected_geometry = (590, 557, 292, 265, 556, 21, 19)
        elif v32_authority:
            expected_geometry = (588, 555, 291, 264, 554, 21, 19)
        elif v31_authority:
            expected_geometry = (581, 548, 288, 260, 547, 21, 19)
        elif v30_authority:
            expected_geometry = (576, 544, 285, 259, 543, 20, 18)
        elif v29_authority:
            expected_geometry = (574, 542, 284, 258, 541, 20, 18)
        elif v28_authority:
            expected_geometry = (568, 536, 280, 256, 535, 20, 18)
        elif v27_authority:
            expected_geometry = (560, 528, 275, 253, 527, 20, 18)
        elif v26_authority:
            expected_geometry = (558, 526, 274, 252, 525, 20, 18)
        elif v25_authority:
            expected_geometry = (556, 524, 273, 251, 523, 20, 18)
        elif v24_authority:
            expected_geometry = (554, 522, 272, 250, 521, 20, 18)
        elif v23_authority:
            expected_geometry = (544, 512, 265, 247, 511, 20, 18)
        elif v22_authority:
            expected_geometry = (539, 507, 263, 244, 506, 20, 18)
        elif clean_authority:
            expected_geometry = (535, 503, 261, 242, 502, 20, 18)
        elif cfapi_p1_authority:
            expected_geometry = (530, 499, 259, 240, 498, 19, 17)
        elif h10c4e_b1_authority:
            expected_geometry = (527, 496, 257, 239, 495, 19, 17)
        elif h10c4e_a1_authority:
            expected_geometry = (522, 492, 256, 236, 491, 18, 16)
        elif h10c4d_authority:
            expected_geometry = (520, 490, 255, 235, 489, 18, 16)
        elif h10c4c_authority:
            expected_geometry = (513, 484, 253, 231, 483, 17, 15)
        elif h10c4b_authority:
            expected_geometry = (504, 476, 253, 223, 475, 16, 14)
        elif h10c3_authority:
            expected_geometry = (498, 471, 251, 220, 470, 15, 13)
        elif h10c2_authority:
            expected_geometry = (497, 471, 251, 220, 470, 14, 12)
        elif h10c1_authority:
            expected_geometry = (496, 471, 251, 220, 470, 13, 11)
        elif h10b2_authority:
            expected_geometry = (492, 468, 251, 217, 467, 12, 10)
        elif h10b_authority:
            expected_geometry = (486, 463, 250, 213, 462, 11, 9)
        elif h10_authority:
            expected_geometry = (482, 460, 249, 211, 459, 10, 8)
        elif bridge_authority:
            expected_geometry = (479, 458, 248, 210, 457, 9, 7)
        elif aead_authority:
            expected_geometry = (478, 457, 248, 209, 456, 9, 7)
        elif worker_transport_authority:
            expected_geometry = (475, 455, 247, 208, 454, 8, 6)
        else:
            expected_geometry = (474, 454, 247, 207, 453, 8, 6)
        actual_geometry = tuple(counts[key] for key in ("material", "sourceRoles", "potentialTU", "headers",
                                                       "stagedConventional", "cmakeRoles", "stagedCmake"))
        need(configured_rows == 166 and configured_tu == 158
             and actual_geometry == expected_geometry and counts["stagedConventionalMissing"] == 1
             and all(path in enrolled and path not in configured
                     and (path in cmake if kind == "cmake" else conventional.get(path) == kind)
                     for path, kind in standalone_authority), "standalone material-only geometry")
        if worker_transport_authority:
            need(all(path in enrolled and path not in configured and conventional.get(path) == "header"
                     for path in worker_transport_authority), "worker transport header material-only geometry")
        if aead_authority:
            need(all(path in enrolled and path not in configured
                     and (path in cmake if kind == "cmake" else conventional.get(path) == kind)
                     for path, kind in aead_authority), "AEAD structural material-only geometry")
        if bridge_authority:
            need(all(path in enrolled and path not in configured and conventional.get(path) == "header"
                     for path in bridge_authority), "bridge header material-only geometry")
        if h10_authority:
            need(all(path in enrolled and path not in configured
                     and (path in cmake if kind == "cmake" else conventional.get(path) == kind)
                     for path, kind in h10_authority), "H10 stage A material-only geometry")
        if h10b_authority:
            need(all(path in enrolled and path not in configured
                     and (path in cmake if kind == "cmake" else conventional.get(path) == kind)
                     for path, kind in h10b_authority), "H10 stage B1 material-only geometry")
        if h10b2_authority:
            need(all(path in enrolled and path not in configured
                     and (path in cmake if kind == "cmake" else conventional.get(path) == kind)
                     for path, kind in h10b2_authority), "H10 stage B2 material-only geometry")
        if h10c1_authority:
            need(all(path in enrolled and path not in configured
                     and (path in cmake if kind == "cmake" else conventional.get(path) == kind)
                     for path, kind in h10c1_authority), "H10 stage C1 material-only geometry")
        if h10c2_authority:
            need(all(path in enrolled and path not in configured and path in cmake and kind == "cmake"
                     for path, kind in h10c2_authority), "H10 stage C2 material-only geometry")
        if h10c3_authority:
            need(all(path in enrolled and path not in configured and path in cmake and kind == "cmake"
                     for path, kind in h10c3_authority), "H10 stage C3 material-only geometry")
        if h10c4b_authority:
            need(all(path in enrolled and path not in configured
                     and (path in cmake if kind == "cmake" else conventional.get(path) == kind)
                     for path, kind in h10c4b_authority), "H10 stage C4b material-only geometry")
        if h10c4c_authority:
            need(all(path in enrolled and path not in configured
                     and (path in cmake if kind == "cmake" else conventional.get(path) == kind)
                     for path, kind in h10c4c_authority), "H10 stage C4c material-only geometry")
        if h10c4d_authority:
            need(all(path in enrolled and path not in configured
                     and (path in cmake if kind == "cmake" else conventional.get(path) == kind)
                     for path, kind in h10c4d_authority), "H10 stage C4d material-only geometry")
        if h10c4e_a1_authority:
            need(all(path in enrolled and path not in configured and conventional.get(path) == kind
                     for path, kind in h10c4e_a1_authority), "H10 stage C4e A1 material-only geometry")
        if h10c4e_b1_authority:
            need(all(path in enrolled and path not in configured
                     and (path in cmake if kind == "cmake" else conventional.get(path) == kind)
                     for path, kind in h10c4e_b1_authority), "H10 stage C4e B1 material-only geometry")
        if cfapi_p1_authority:
            need(all(path in enrolled and path not in configured and conventional.get(path) == kind
                     for path, kind in cfapi_p1_authority), "CFAPI P1 material-only geometry")
        if clean_authority:
            need(all(path in enrolled and path not in configured
                     and (path in cmake if kind == "cmake" else conventional.get(path) == kind)
                     for path, kind in clean_authority), "independent clean generation material-only geometry")
        if v22_authority:
            need(all(path in enrolled and path not in configured and conventional.get(path) == kind
                     for path, kind in v22_authority), "independent paired clean recovery and range material-only geometry")
        if v23_authority:
            need(all(path in enrolled and path not in configured and conventional.get(path) == kind
                     for path, kind in v23_authority), "independent paired cold reopen and ticket material-only geometry")
        if v24_authority:
            need(all(path in enrolled and path not in configured and conventional.get(path) == kind
                     for path, kind in v24_authority), "combined clean native transport, vault and request ledger material-only geometry")
        if v25_authority:
            need(all(path in enrolled and path not in configured and conventional.get(path) == kind
                     for path, kind in v25_authority), "independent Store feature policy material-only geometry")
        if v26_authority:
            need(all(path in enrolled and conventional.get(path) == kind and path not in configured
                     for path, kind in v26_authority), "independent clean CFAPI emit material-only geometry")
        if v27_authority:
            need(all(path in enrolled and conventional.get(path) == kind and path not in configured
                     for path, kind in v27_authority), "independent clean persistent vault material-only geometry")
        if v28_authority:
            need(all(path in enrolled and conventional.get(path) == kind and path not in configured
                     for path, kind in v28_authority), "paired clean native continuation and emit claim bridge material-only geometry")
        if v29_authority:
            need(all(path in enrolled and conventional.get(path) == kind and path not in configured
                     for path, kind in v29_authority), "combined clean local capacity and native persistent metadata material-only geometry")
        if v30_authority:
            need(all(path in enrolled and conventional.get(path) == kind and path not in configured
                     for path, kind in v30_authority), "dirty writeback journal material-only geometry")
        if v31_authority:
            need(all(path in enrolled and path not in configured
                     and (path in cmake if kind == "cmake" else conventional.get(path) == kind)
                     for path, kind in v31_authority), "independent clean product seed material-only geometry")
        if v32_authority:
            need(all(path in enrolled and conventional.get(path) == kind and path not in configured
                     for path, kind in v32_authority), "independent bounded compression research material-only geometry")
        if v33_authority:
            need(all(path in enrolled and conventional.get(path) == kind and path not in configured
                     for path, kind in v33_authority), "independent committed read-only snapshot material-only geometry")
        if v34_authority:
            need(all(path in enrolled and conventional.get(path) == kind and path not in configured
                     for path, kind in v34_authority), "independent native snapshot regression material-only geometry")
        if v35_authority:
            need(all(path in enrolled and conventional.get(path) == kind and path not in configured
                     for path, kind in v35_authority), "independent portable native cancel model material-only geometry")
        if v36_authority:
            need(all(path in enrolled and conventional.get(path) == kind and path not in configured
                     for path, kind in v36_authority), "independent native snapshot combined material-only geometry")
        if v37_authority:
            need(all(path in enrolled and conventional.get(path) == kind and path not in configured
                     for path, kind in v37_authority), "independent Store provider owner material-only geometry")
        if v38_authority:
            need(all(path in enrolled and conventional.get(path) == kind and path not in configured
                     for path, kind in v38_authority), "independent native caller token metadata material-only geometry")
        if v39_authority:
            need(all(path in enrolled and conventional.get(path) == kind and path not in configured
                     for path, kind in v39_authority), "independent clean Windows product CLI material-only geometry")
        if v40_authority:
            need(all(path in enrolled and conventional.get(path) == kind and path not in configured
                     for path, kind in v40_authority), "independent native cancellation fixture material-only geometry")
        if v41_authority:
            need(all(path in enrolled and conventional.get(path) == kind and path not in configured
                     for path, kind in v41_authority), "independent P1 runtime model material-only geometry")
        if v42_authority:
            need(all(path in enrolled and path not in configured
                     and ((kind == "cmake" and path in cmake and path not in conventional)
                          or (kind in ("header", "potential-TU") and conventional.get(path) == kind and path not in cmake))
                     for path, kind in v42_authority), "independent common CPU block material-only geometry")
        if v43_authority:
            need(all(path in enrolled and path not in configured
                     and ((kind == "cmake" and path in cmake and path not in conventional)
                          or (kind in ("header", "potential-TU") and conventional.get(path) == kind and path not in cmake))
                     for path, kind in v43_authority), "independent FS fixed16 grouping material-only geometry")
        if v44_authority:
            need(all(path in enrolled and path not in configured and path not in cmake
                     and conventional.get(path) == kind
                     for path, kind in v44_authority), "independent P1 READY/GO test-only material geometry")
        if v45_authority:
            need(all(path in enrolled and path not in configured and path not in cmake
                     and conventional.get(path) == kind
                     for path, kind in v45_authority), "independent P1 parent/capture compile-only material geometry")
        if v46_authority:
            need(all(path in enrolled and path not in configured and path not in cmake
                     and conventional.get(path) == kind
                     for path, kind in v46_authority), "independent P1 clean file UI fixture material geometry")
        if v47_authority:
            need(all(path in enrolled and path not in configured and path not in cmake
                     and conventional.get(path) == kind
                     for path, kind in v47_authority), "independent P1 clean file UI receipt bridge material geometry")
        if v48_authority:
            need(all(path in enrolled and path not in configured and path not in cmake
                     and conventional.get(path) == kind
                     for path, kind in v48_authority), "independent fixed16 COW reuse material geometry")
        if v49_authority:
            need(all(path in enrolled and path not in configured and path not in cmake
                     and conventional.get(path) == kind
                     for path, kind in v49_authority), "independent P1 borrow-aware no-child material geometry")
        if v50_authority:
            need(all(path in enrolled and path not in configured and path not in cmake
                     and conventional.get(path) == kind
                     for path, kind in v50_authority), "independent P1 file confirmation material geometry")
        if v51_authority:
            need(all(path in enrolled and path not in configured and path not in cmake
                     and conventional.get(path) == kind
                     for path, kind in v51_authority), "independent P1 fake publication models material geometry")
        if v52_authority:
            need(all(path in enrolled and path not in configured and path not in cmake
                     and conventional.get(path) == kind
                     for path, kind in v52_authority), "independent P1 CFAPI local projection material geometry")
        if v53_authority:
            need(all(path in enrolled and path not in configured and path not in cmake
                     and conventional.get(path) == kind
                     for path, kind in v53_authority), "combined standalone record-lane and Store entitlement adapter material geometry")
        if v54_authority:
            need(all(path in enrolled and path not in configured and path not in cmake
                     and conventional.get(path) == kind
                     for path, kind in v54_authority), "standalone product operation policy material geometry")
        if v55_authority:
            need(all(path in enrolled and path not in configured and path not in cmake
                     and conventional.get(path) == kind
                     for path, kind in v55_authority), "standalone CFAPI failed-completion material geometry")
        if v56_authority:
            need(all(path in enrolled and path not in configured and path not in cmake
                     and conventional.get(path) == kind
                     for path, kind in v56_authority), "distinct new17 gateway material geometry")
        if v57_authority:
            need(all(path in enrolled and path not in configured and path not in cmake
                     and conventional.get(path) == kind
                     for path, kind in v57_authority), "tiny new17 gateway entry material geometry")
        if v58_authority:
            need(all(path in enrolled and path not in configured and path not in cmake
                     and conventional.get(path) == kind
                     for path, kind in v58_authority), "grouped mixed1024 material geometry")
        if v59_authority:
            need(all(path in enrolled and path not in configured and path not in cmake
                     and conventional.get(path) == kind
                     for path, kind in v59_authority), "dormant portable native UI controller material geometry")
        if v60_authority:
            need(all(path in enrolled and path in cmake and path not in configured and path not in conventional
                     for path, _ in v60_authority), "clean portable QA17 CMake material geometry")
        if v61_authority:
            need(all(path in enrolled and path not in configured and path not in cmake
                     and conventional.get(path) == kind
                     for path, kind in v61_authority), "portable CFAPI detach evidence material geometry")
        if v62_authority:
            need(all(path in enrolled and path not in configured and path not in cmake
                     and conventional.get(path) == kind
                     for path, kind in v62_authority), "portable CFAPI directory path material geometry")
    else:
        need(not any(path in source_material for path, _ in STANDALONE_AUTHORITY),
             "standalone material without exact authority")
    if not worker_transport_authority:
        need(not any(path in source_material for path in WORKER_TRANSPORT_HEADER_AUTHORITY),
             "worker transport header without exact authority")
    if not aead_authority:
        need(not any(path in source_material for path, _ in AEAD_STRUCTURAL_AUTHORITY),
             "AEAD structural material without exact authority")
    if not bridge_authority:
        need(not any(path in source_material for path in BRIDGE_HEADER_AUTHORITY),
             "bridge header material without exact authority")
    if not h10_authority:
        need(not any(path in source_material for path, _ in H10_STAGE_A_AUTHORITY),
             "H10 stage A material without exact authority")
    if not h10b_authority:
        need(not any(path in source_material for path, _ in H10_STAGE_B1_AUTHORITY),
             "H10 stage B1 material without exact authority")
    if not h10b2_authority:
        need(not any(path in source_material for path, _ in H10_STAGE_B2_AUTHORITY),
             "H10 stage B2 material without exact authority")
    if not h10c1_authority:
        need(not any(path in source_material for path, _ in H10_STAGE_C1_AUTHORITY),
             "H10 stage C1 material without exact authority")
    if not h10c2_authority:
        need(not any(path in source_material for path, _ in H10_STAGE_C2_AUTHORITY),
             "H10 stage C2 material without exact authority")
    if not h10c3_authority:
        need(not any(path in source_material for path, _ in H10_STAGE_C3_AUTHORITY),
             "H10 stage C3 material without exact authority")
    if not h10c4b_authority:
        need(not any(path in source_material for path, _ in H10_STAGE_C4B_AUTHORITY),
             "H10 stage C4b material without exact authority")
    if not h10c4c_authority:
        need(not any(path in source_material for path, _ in H10_STAGE_C4C_AUTHORITY),
             "H10 stage C4c material without exact authority")
    if not h10c4d_authority:
        need(not any(path in source_material for path, _ in H10_STAGE_C4D_AUTHORITY),
             "H10 stage C4d material without exact authority")
    if not h10c4e_a1_authority:
        need(not any(path in source_material for path, _ in H10_STAGE_C4E_A1_AUTHORITY),
             "H10 stage C4e A1 material without exact authority")
    if not h10c4e_b1_authority:
        need(not any(path in source_material for path, _ in H10_STAGE_C4E_B1_AUTHORITY),
             "H10 stage C4e B1 material without exact authority")
    if not cfapi_p1_authority:
        need(not any(path in source_material for path, _ in CFAPI_P1_AUTHORITY),
             "CFAPI P1 material without exact authority")
    if not clean_authority:
        need(not any(path in source_material for path, _ in CLEAN_GENERATION_AUTHORITY),
             "independent clean material without exact authority")
    if not v22_authority:
        need(not any(path in source_material for path, _ in CLEAN_V22_AUTHORITY),
             "independent paired clean recovery and range material without exact authority")
    if not v23_authority:
        need(not any(path in source_material for path, _ in CLEAN_V23_AUTHORITY),
             "independent paired cold reopen and ticket material without exact authority")
    if not v24_authority:
        need(not any(path in source_material for path, _ in CLEAN_V24_AUTHORITY),
             "combined clean native transport, vault and request ledger material without exact authority")
    if not v25_authority:
        need(not any(path in source_material for path, _ in STORE_FEATURE_POLICY_AUTHORITY),
             "independent Store feature policy material without exact authority")
    if not v26_authority:
        need(not any(path in source_material for path, _ in CLEAN_CFAPI_EMIT_AUTHORITY),
             "independent clean CFAPI emit material without exact authority")
    if not v27_authority:
        need(not any(path in source_material for path, _ in CLEAN_PERSISTENT_VAULT_AUTHORITY),
             "independent clean persistent vault material without exact authority")
    if not v28_authority:
        need(not any(path in source_material for path, _ in CLEAN_NATIVE_BRIDGE_AUTHORITY),
             "paired clean native continuation and emit claim bridge material without exact authority")
    if not v29_authority:
        need(not any(path in source_material for path, _ in CLEAN_V29_AUTHORITY),
             "combined clean local capacity and native persistent metadata material without exact authority")
    if not v30_authority:
        need(not any(path in source_material for path, _ in CLEAN_DIRTY_WRITEBACK_JOURNAL_AUTHORITY),
             "dirty writeback journal material without exact authority")
    if not v31_authority:
        need(not any(path in source_material for path, _ in CLEAN_PRODUCT_SEED_AUTHORITY),
             "independent clean product seed material without exact authority")
    if not v32_authority:
        need(not any(path in source_material for path, _ in CLEAN_BOUNDED_COMPRESSION_RESEARCH_AUTHORITY),
             "independent bounded compression research material without exact authority")
    if not v33_authority:
        need(not any(path in source_material for path, _ in CLEAN_COMMITTED_READONLY_SNAPSHOT_AUTHORITY),
             "independent committed read-only snapshot material without exact authority")
    if not v34_authority:
        need(not any(path in source_material for path, _ in CLEAN_NATIVE_SNAPSHOT_REGRESSION_AUTHORITY),
             "independent native snapshot regression material without exact authority")
    if not v35_authority:
        need(not any(path in source_material for path, _ in CLEAN_NATIVE_CANCEL_MODEL_AUTHORITY),
             "independent portable native cancel model material without exact authority")
    if not v36_authority:
        need(not any(path in source_material for path, _ in CLEAN_NATIVE_SNAPSHOT_COMBINED_AUTHORITY),
             "independent native snapshot combined material without exact authority")
    if not v37_authority:
        need(not any(path in source_material for path, _ in CLEAN_STORE_PROVIDER_OWNER_AUTHORITY),
             "independent Store provider owner material without exact authority")
    if not v38_authority:
        need(not any(path in source_material for path, _ in CLEAN_NATIVE_CALLER_TOKEN_METADATA_AUTHORITY),
             "independent native caller token metadata material without exact authority")
    if not v39_authority:
        need(not any(path in source_material for path, _ in CLEAN_PRODUCT_WINDOWS_CLI_AUTHORITY),
             "independent clean Windows product CLI material without exact authority")
    if not v40_authority:
        need(not any(path in source_material for path, _ in CLEAN_NATIVE_CANCEL_FIXTURE_AUTHORITY),
             "independent native cancellation fixture material without exact authority")
    if not v41_authority:
        need(not any(path in source_material for path, _ in CLEAN_PRODUCT_P1_RUNTIME_MODELS_AUTHORITY),
             "independent P1 runtime model material without exact authority")
    if not v42_authority:
        need(not any(path in source_material for path, _ in CLEAN_COMMON_CPU_BLOCK_AUTHORITY),
             "independent common CPU block material without exact authority")
    if not v43_authority:
        need(not any(path in source_material for path, _ in CLEAN_FS_FIXED16_GROUPING_AUTHORITY),
             "independent FS fixed16 grouping material without exact authority")
    if not v44_authority:
        need(not any(path in source_material for path, _ in CLEAN_PRODUCT_P1_READY_GO_TEST_AUTHORITY),
             "independent P1 READY/GO test-only material without exact authority")
    if not v45_authority:
        need(not any(path in source_material for path, _ in CLEAN_PRODUCT_P1_PARENT_CAPTURE_COMPILE_AUTHORITY),
             "independent P1 parent/capture compile-only material without exact authority")
    if not v46_authority:
        need(not any(path in source_material for path, _ in CLEAN_PRODUCT_P1_CLEAN_FILE_UI_FIXTURE_AUTHORITY),
             "independent P1 clean file UI fixture material without exact authority")
    if not v47_authority:
        need(not any(path in source_material for path, _ in CLEAN_PRODUCT_P1_CLEAN_FILE_UI_RECEIPT_BRIDGE_AUTHORITY),
             "independent P1 clean file UI receipt bridge material without exact authority")
    if not v48_authority:
        need(not any(path in source_material for path, _ in CLEAN_FS_FIXED16_COW_REUSE_AUTHORITY),
             "independent fixed16 COW reuse material without exact authority")
    if not v49_authority:
        need(not any(path in source_material for path, _ in CLEAN_PRODUCT_P1_BORROW_NO_CHILD_AUTHORITY),
             "independent P1 borrow-aware no-child material without exact authority")
    if not v50_authority:
        need(not any(path in source_material for path, _ in CLEAN_PRODUCT_P1_FILE_CONFIRMATION_AUTHORITY),
             "independent P1 file confirmation material without exact authority")
    if not v51_authority:
        need(not any(path in source_material for path, _ in CLEAN_PRODUCT_P1_FAKE_PUBLICATION_MODELS_AUTHORITY),
             "independent P1 fake publication models material without exact authority")
    if not v52_authority:
        need(not any(path in source_material for path, _ in CLEAN_PRODUCT_P1_CFAPI_LOCAL_PROJECTION_R0_AUTHORITY),
             "independent P1 CFAPI local projection material without exact authority")
    if not v53_authority:
        need(not any(path in source_material for path, _ in CLEAN_V53_AUTHORITY),
             "combined standalone record-lane and Store entitlement adapter material without exact authority")
    if not v54_authority:
        need(not any(path in source_material for path, _ in CLEAN_V54_AUTHORITY),
             "standalone product operation policy material without exact authority")
    if not v55_authority:
        need(not any(path in source_material for path, _ in CLEAN_V55_AUTHORITY),
             "standalone CFAPI failed-completion material without exact authority")
    if not v56_authority:
        need(not any(path in source_material for path, _ in CLEAN_V56_AUTHORITY),
             "distinct new17 gateway material without exact authority")
    if not v57_authority:
        need(not any(path in source_material for path, _ in CLEAN_V57_AUTHORITY),
             "tiny new17 gateway entry material without exact authority")
    if not v58_authority:
        need(not any(path in source_material for path, _ in NATIVE_GROUPED_MIXED1024_R2_AUTHORITY),
             "grouped mixed1024 material without exact authority")
    if not v59_authority:
        need(not any(path in source_material for path, _ in CLEAN_V59_AUTHORITY),
             "dormant portable native UI controller material without exact authority")
    if not v60_authority:
        need(not any(path in source_material for path, _ in CLEAN_V60_AUTHORITY),
             "clean portable QA17 CMake material without exact authority")
    if not v61_authority:
        need(not any(path in source_material for path, _ in CLEAN_V61_AUTHORITY),
             "portable CFAPI detach evidence material without exact authority")
    if not v62_authority:
        need(not any(path in source_material for path, _ in CLEAN_V62_AUTHORITY),
             "portable CFAPI directory path material without exact authority")
    mixed = root_observed(source_material, GROUPED_MIXED_ROOT_PIN)
    need(mixed == bool(v58_authority)
         and ((mixed and doc["options"].get(GROUPED_MIXED_OPTION) == "OFF")
              or (not mixed and GROUPED_MIXED_OPTION not in doc["options"])), "exact grouped mixed root option")
    actual_material_bytes = verify_material(source_material, doc["material"])
    need(actual_material_bytes == doc["counts"]["materialBytes"]
         and len(source_material) == doc["counts"]["material"], "source closure")
    need(type(extended) is bool and type(receipts) is bool and not (extended and receipts),
         "fixed distinct profile modes")
    current_root = receipt_root_observed(source_material)
    projection = projection_root_observed(source_material)
    need(projection == bool(cfapi_p1_authority)
         and ((projection and doc["options"].get(PROJECTION_OPTION) == "OFF") or
              (not projection and PROJECTION_OPTION not in doc["options"])), "base local projection option authority")
    need((current_root and doc["options"].get(RECEIPT_OPTION) == "OFF") or
         (not current_root and RECEIPT_OPTION not in doc["options"]), "base receipt option authority")
    if receipts:
        need(current_root and h10c4c_authority == H10_STAGE_C4C_AUTHORITY and
             h10c4d_authority == H10_STAGE_C4D_AUTHORITY, "receipt current C19/C20/C21 authority")
        doc = receipt_extended_policy(doc)
        configured_rows, configured_targets, configured_tu, expected_not_configured = (
            172, 113, 164, 171 if v59_authority else 170 if v58_authority else 169 if v57_authority else 168 if v56_authority else 166 if v55_authority else 165 if v54_authority else 164 if v53_authority else 161 if v52_authority else 160 if v51_authority else 158 if v50_authority else 157 if v49_authority else 153 if v48_authority else 152 if v47_authority else 151 if v46_authority else 150 if v45_authority else 145 if v44_authority else 143 if v43_authority else 142 if v42_authority else 138 if v41_authority else 136 if v40_authority else 134 if v39_authority else 133 if v38_authority else 132 if v37_authority else 131 if v36_authority else 129 if v35_authority else 128 if v34_authority else 128 if v33_authority else 127 if v32_authority else 124 if v31_authority else 121 if v30_authority else 120 if v29_authority else 116 if v28_authority else 111 if v27_authority else 110 if v26_authority else 109 if v25_authority else 108 if v24_authority else 101 if v23_authority else 99 if v22_authority else 97 if clean_authority else 95 if cfapi_p1_authority else 93 if h10c4e_b1_authority else 92 if h10c4e_a1_authority else 91)
    elif extended:
        need(h10c4c_authority == H10_STAGE_C4C_AUTHORITY, "extended preceding C18 authority")
        doc = extended_policy(doc)
        configured_rows, configured_targets, configured_tu, expected_not_configured = (
            170, 111, 162, 173 if v59_authority else 172 if v58_authority else 171 if v57_authority else 170 if v56_authority else 168 if v55_authority else 167 if v54_authority else 166 if v53_authority else 163 if v52_authority else 162 if v51_authority else 160 if v50_authority else 159 if v49_authority else 155 if v48_authority else 154 if v47_authority else 153 if v46_authority else 152 if v45_authority else 147 if v44_authority else 145 if v43_authority else 144 if v42_authority else 140 if v41_authority else 138 if v40_authority else 136 if v39_authority else 135 if v38_authority else 134 if v37_authority else 133 if v36_authority else 131 if v35_authority else 130 if v34_authority else 130 if v33_authority else 129 if v32_authority else 126 if v31_authority else 123 if v30_authority else 122 if v29_authority else 118 if v28_authority else 113 if v27_authority else 112 if v26_authority else 111 if v25_authority else 110 if v24_authority else 103 if v23_authority else 101 if v22_authority else 99 if clean_authority else 97 if cfapi_p1_authority else 95 if h10c4e_b1_authority else 94 if h10c4e_a1_authority else 93 if h10c4d_authority else 91)
    need(type(capture) is dict and capture.get("state") ==
         "SELECTED_FS_CONFIGURATION_SOURCE_CUSTODY_ONLY"
         and capture.get("repository_coverage") == "UNASSESSED", "capture state")
    cfg = capture["configuration"]
    need(type(cfg) is dict and cfg.get("state") == "SELECTED_CMAKE_CONFIGURATION_CONSISTENCY_ONLY"
         and cfg.get("complete_repository_coverage") == "UNASSESSED"
         and type(cfg.get("selected_targets")) is int and cfg["selected_targets"] == configured_targets
         and type(cfg.get("selected_units")) is int and cfg["selected_units"] == configured_rows
         and type(cfg.get("all_configured_targets")) is int and configured_targets <= cfg["all_configured_targets"] <= 4096,
         "actual selected configuration census")
    sub = cfg["subject"]
    need(type(sub) is dict and sub.keys() ==
         {"source_root", "build_root", "report_root", "compiler", "include_roots", "expected"},
         "configuration subject")
    source, build, reports = (absolute(sub[k]) for k in ("source_root", "build_root", "report_root"))
    need(build == source + "/build-portable" and not inside(reports, source)
         and not inside(source, reports), "separate report/build roles")
    compiler = sub["compiler"]
    need(type(compiler) is dict and compiler.keys() == {"c", "cxx"}
         and compiler["c"] != compiler["cxx"]
         and all(not inside(absolute(v), source) and not inside(v, reports) for v in compiler.values()),
         "exact outside compiler roles")
    need(type(sub["include_roots"]) is list and sorted(below(path, source) for path in sub["include_roots"])
         == doc["includes"], "independent exact include root set")
    cache_identity = exact_cache(cache, source, build, compiler, doc["options"])
    exact_roles = set()
    need(type(sub["expected"]) is list and len(sub["expected"]) == configured_rows, "subject row census")
    for r in sub["expected"]:
        need(type(r) is dict and r.keys() == {"source", "output", "language", "target"},
             "subject row")
        exact_roles.add((r["target"], below(r["source"], source), r["language"], below(r["output"], build)))
    expect = {tuple(row[:4]) for row in doc["configured"]}
    need(exact_roles == expect, "independent enrolled target/source/object occurrences")
    admitted = cfg["admission"]
    need(type(admitted) is dict and admitted.get("state") == "ADMISSION_CONSISTENCY_ONLY_NO_EXECUTION"
         and admitted.get("whole_repository_coverage") == "UNASSESSED"
         and type(admitted.get("selected_units")) is int and admitted["selected_units"] == configured_rows
         and type(admitted.get("rows")) is list and len(admitted["rows"]) == configured_rows, "admitted row roster")
    actual = []
    actual_reports = set()
    for number, row in enumerate(admitted["rows"]):
        need(type(row) is dict and row.keys() ==
             {"source", "target", "object", "directory", "report", "argv"}
             and row["directory"] == build and type(row["argv"]) is list
             and all(type(x) is str and 0 < len(x) <= 4096 for x in row["argv"])
             and len(row["argv"]) > 7, "admitted analyzer row")
        src, obj = below(row["source"], source), below(row["object"], build)
        report = row["report"]
        need(report == reports + f"/unit-{number:05d}.sarif" and report not in actual_reports,
             "exact distinct report role")
        actual_reports.add(report)
        args = row["argv"]
        lang = "c" if src.endswith(".c") else "cxx"
        need(args[0] == compiler[lang]
             and args[-6:] == ["--analyze", "-Xanalyzer", "-analyzer-output=sarif", "-o", report, row["source"]],
             "exact analyzer-only suffix")
        flags = []
        i = 1
        while i < len(args) - 6:
            arg = args[i]
            i += 1
            if arg == "-I":
                need(i < len(args)-6, "explicit include operand")
                flags.extend(("-I", "@SOURCE@/" + below(args[i], source)))
                i += 1
            else:
                flags.append(arg)
        actual.append([row["target"], src, lang, obj, flags])
    need(len(actual_reports) == configured_rows and sorted(actual) == doc["configured"],
         "actual selected semantic command census")
    selected = {row[1] for row in actual}
    dispositions = {
        row[0]: ("CONFIGURED_TU" if row[0] in selected else
                 "HEADER_DEPENDENCY_COVERAGE_UNASSESSED" if row[1] == "header" else
                 "NOT_CONFIGURED_IN_L0")
        for row in doc["sourceCensus"]
    }
    need(len(dispositions) == doc["counts"]["sourceRoles"]
         and sum(x == "CONFIGURED_TU" for x in dispositions.values()) == configured_tu
         and sum(x == "NOT_CONFIGURED_IN_L0" for x in dispositions.values()) == expected_not_configured
         and sum(x == "HEADER_DEPENDENCY_COVERAGE_UNASSESSED" for x in dispositions.values())
         == doc["counts"]["headers"],
         "all tracked source role dispositions")
    state = ("FS_RECEIPT_EXTENDED_SELECTED_CONFIGURATION_COMPOSITION_ONLY" if receipts else
             "FS_EXTENDED_SELECTED_CONFIGURATION_COMPOSITION_ONLY" if extended else
             "FS_L0_SELECTED_CONFIGURATION_COMPOSITION_ONLY")
    return {"state": state,
            "source_material_roles": len(source_material), "source_material_bytes": actual_material_bytes,
            "cache": cache_identity, "selected_targets": configured_targets, "selected_rows": configured_rows,
            "selected_distinct_tu": configured_tu, "not_configured_tu": expected_not_configured,
            "headers_dependency_coverage_unassessed": doc["counts"]["headers"],
            "dispositions": dispositions, "actors_executed_by_this_gate": False,
            "analyzer_coverage": "UNASSESSED", "repository_coverage": "UNASSESSED"}
