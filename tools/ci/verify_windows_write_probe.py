#!/usr/bin/env python3
"""Strict native writable-trial evidence closure. Hosted execution; no repair."""
from __future__ import annotations
import argparse
import json
import os
from pathlib import Path
import re
import stat
import struct

CAP = 4 * 1024 * 1024
REAPER_CAP = 64 * 1024 * 1024
REPORT_CAP = 2048
BASE = {"schema", "phase", "commit", "source_process", "observer_process",
        "user_bytes", "inode", "namespace_sequence", "generation", "image_bytes",
        "image_cap", "contexts", "explicit_flush_observed", "cpu_verified",
        "dispatcher_stopped", "gpu"}
EXTRA = {"profile", "file_count", "creation_time", "last_access_time", "last_write_time", "change_time", "attributes", "reservation",
         "data_digest", "security_digest", "keep_digest"}
PROFILES = {"basic", "mutations", "delete", "crash", "restart", "crash-restart"}
EXTERNAL_PROFILES = {"basic", "mutations", "delete", "crash", "restart", "crash-restart"}
RESTART = {"restart", "crash-restart"}
EXTERNAL = {"source_protocol", "client_process", "host_self_io_rejected", "client_flush_callback_observed"}
RESTART_EXTRA = {"state_digest", "source_ack_digest", "resumer_process"}
HEX = re.compile(r"[0-9a-f]{64}\Z")
SHA = re.compile(r"[0-9a-f]{40}\Z")

def require(ok: bool, message: str) -> None:
    if not ok:
        raise ValueError(message)

def integer(item: dict, key: str, minimum: int, maximum: int) -> None:
    value = item[key]
    require(type(value) is int and minimum <= value <= maximum, f"invalid {key}")

def validate_pair(writer: dict, verifier: dict, profile: str, commit: str, *, require_external: bool = False) -> dict:
    require(profile in PROFILES and SHA.fullmatch(commit) is not None, "invalid selected scope")
    extended = profile != "basic"
    external = type(writer) is dict and bool(set(writer) & EXTERNAL)
    require(not external or profile in EXTERNAL_PROFILES, "external protocol on wrong profile")
    require(not require_external or external, "live selected campaign requires an external client")
    fields = BASE | (EXTRA if extended else set()) | (EXTERNAL if external else set())
    expected_phase = "ack" if profile in {"crash", "crash-restart"} else "state" if extended else "write"
    size, inode, count = {"basic": (7001, 2, 1), "mutations": (89, 2, 2),
                          "delete": (37, 3, 1), "crash": (7001, 2, 1),
                          "restart": (7001, 2, 1), "crash-restart": (7001, 2, 1)}[profile]
    for item, phase in ((writer, expected_phase), (verifier, "verify")):
        required = fields | (RESTART_EXTRA if profile in RESTART and phase == "verify" else set())
        require(type(item) is dict and set(item) == required, "missing/unknown report fields")
        integer(item, "schema", 2 if extended else 1, 2 if extended else 1)
        require(item["phase"] == phase and item["commit"] == commit, "wrong phase/source")
        for key in ("source_process", "observer_process"):
            integer(item, key, 1, 2**32 - 1)
        integer(item, "user_bytes", size, size)
        integer(item, "inode", inode, inode)
        integer(item, "namespace_sequence", 1, 2**63 - 1)
        integer(item, "generation", 1, 2**63 - 1)
        integer(item, "image_bytes", 131072, CAP)
        integer(item, "image_cap", CAP, CAP)
        integer(item, "contexts", 1 if phase == "ack" else 0, 256 if phase == "ack" else 0)
        for key in ("explicit_flush_observed", "cpu_verified", "dispatcher_stopped", "gpu"):
            require(type(item[key]) is bool, f"non-boolean {key}")
        require(item["explicit_flush_observed"] == (phase != "verify") and item["cpu_verified"]
                and item["dispatcher_stopped"] == (phase not in {"ack", "verify"})
                and not item["gpu"], "invalid flush/observer/retirement claim")
        if external:
            require(item["source_protocol"] == "external-client", "unknown source actor protocol")
            integer(item, "client_process", 1, 2**32 - 1)
            require(item["client_process"] != item["source_process"]
                    and item["client_process"] != item["observer_process"], "filesystem host/verifier was its own client")
            for key in ("host_self_io_rejected", "client_flush_callback_observed"):
                require(type(item[key]) is bool and item[key] == (phase != "verify"),
                        "unobserved external client/flush claim")
        if extended:
            require(item["profile"] == profile, "mixed profile")
            integer(item, "file_count", 2 if profile in RESTART and phase == "verify" else count,
                    2 if profile in RESTART and phase == "verify" else count)
            for key in ("creation_time", "last_access_time", "last_write_time", "change_time"):
                integer(item, key, 1, 2**63 - 1)
            integer(item, "attributes", 0, 2**32 - 1)
            integer(item, "reservation", size, 16 * 1024 * 1024)
            require(item["reservation"] % 4096 == 0, "unaligned reservation")
            for key in ("data_digest", "security_digest", "keep_digest"):
                require(type(item[key]) is str and HEX.fullmatch(item[key]) is not None, f"invalid {key}")
            require(item["data_digest"] != "0" * 64 and item["security_digest"] != "0" * 64,
                    "missing data/security integrity")
            require((item["keep_digest"] != "0" * 64) == (profile == "mutations" or (profile in RESTART and phase == "verify")), "missing/foreign kept data")
    require(writer["source_process"] == writer["observer_process"]
            == verifier["source_process"], "source process identity changed")
    # The source child has actually exited before the independent verifier is
    # launched by the C++ supervisor. PID inequality alone is not retirement.
    if external:
        require(writer["client_process"] == verifier["client_process"], "source client identity changed")
    stable = {"user_bytes", "inode", "namespace_sequence", "generation", "image_bytes", "image_cap"}
    if extended:
        stable |= EXTRA - {"profile"}
    if profile in RESTART:
        stable = {"user_bytes", "inode", "image_cap", "creation_time", "attributes", "reservation",
                  "data_digest", "security_digest", "last_write_time", "change_time"}
        require(all(verifier[key] > writer[key] for key in ("namespace_sequence", "generation", "image_bytes")),
                "continuation did not append/publish")
        integer(verifier, "resumer_process", 1, 2**32 - 1)
        if external:
            require(verifier["resumer_process"] != writer["client_process"], "resumer aliased source client")
        for key in ("state_digest", "source_ack_digest"):
            require(type(verifier[key]) is str and HEX.fullmatch(verifier[key]) is not None
                    and verifier[key] != "0" * 64, "invalid restart integrity receipt")
    require(all(writer[key] == verifier[key] for key in stable), "acknowledged state changed/rolled back")
    return {"schema": 1, "commit": commit, "profile": profile, "complete": True,
            "image_bytes": verifier["image_bytes"], "generation": verifier["generation"],
            "namespace_sequence": verifier["namespace_sequence"], "user_bytes": size}

def validate_continuation(writer: dict, continued: dict, verifier: dict, profile: str, commit: str, *, require_external: bool = False) -> dict:
    require(profile in RESTART, "not a restart profile")
    result = validate_pair(writer, verifier, profile, commit, require_external=require_external)
    fields = {"schema", "profile", "phase", "commit", "source_process", "observer_process",
              "source_ack_digest", "continued_state_digest", "generation", "namespace_sequence", "image_bytes"}
    require(type(continued) is dict and set(continued) == fields, "partial/foreign continuation receipt")
    integer(continued, "schema", 1, 1)
    require(continued["profile"] == profile and continued["phase"] == "continued"
            and continued["commit"] == commit, "wrong continuation source/profile")
    for key in ("source_process", "observer_process"):
        integer(continued, key, 1, 2**32 - 1)
    require(continued["source_process"] == writer["source_process"]
            and continued["observer_process"] == verifier["resumer_process"], "continuation process binding changed")
    for key in ("generation", "namespace_sequence", "image_bytes"):
        integer(continued, key, 1, CAP if key == "image_bytes" else 2**63 - 1)
        require(continued[key] == verifier[key], "continuation checkpoint changed after resumed-owner exit")
    for key in ("source_ack_digest", "continued_state_digest"):
        require(type(continued[key]) is str and HEX.fullmatch(continued[key]) is not None
                and continued[key] != "0" * 64, "invalid continuation digest")
    require(continued["source_ack_digest"] == verifier["source_ack_digest"]
            and continued["continued_state_digest"] == verifier["state_digest"],
            "continuation receipt is not the independently observed state")
    return result

def regular(path: Path) -> os.stat_result:
    result = path.lstat()
    require(stat.S_ISREG(result.st_mode) and result.st_nlink == 1
            and not (getattr(result, "st_file_attributes", 0) & 0x400), "unsafe report/image type")
    return result

def owned_fixture(root: Path, fixture: Path) -> None:
    meta = fixture.lstat()
    require(stat.S_ISDIR(meta.st_mode) and not (getattr(meta, "st_file_attributes", 0) & 0x400)
            and fixture.resolve(strict=True).parent == root, "unsafe fixture")

def unique_object(pairs: list[tuple[str, object]]) -> dict:
    result = {}
    for key, value in pairs:
        require(key not in result, "duplicate JSON key")
        result[key] = value
    return result

def read_report_data(path: Path, label: str) -> bytes:
    size = regular(path).st_size
    require(0 < size <= REPORT_CAP, f"{label} byte budget")
    with path.open("rb") as stream:
        data = stream.read(size + 1)
    require(len(data) == size and b"\0" not in data, f"{label} changed/NUL")
    return data

def read_report(path: Path) -> dict:
    return json.loads(read_report_data(path, "report").decode("utf-8"), object_pairs_hook=unique_object)

def read_restart_records(path: Path) -> list[dict]:
    lines = read_report_data(path, "restart report").decode("utf-8").splitlines()
    require(len(lines) == 2 and all(lines), "exactly source and continuation records required")
    return [json.loads(line, object_pairs_hook=unique_object) for line in lines]

def validate_ram_report(report: dict, commit: str, *, require_external: bool = False) -> dict:
    require(type(commit) is str and SHA.fullmatch(commit) is not None, "invalid RAM source commit")
    exact = {
        "schema": 1, "phase": "ram-handoff", "commit": commit,
        "epoch": 2, "user_bytes": 65609, "locked_peak": 16 * 1024**2 + 512 * 1024,
        "locked_after": 0, "contexts": 0, "cpu_verified": True,
        "mounted": True, "unmounted": True, "recovered_capacity_failure": True,
        "gpu": False, "complete": True,
        "stale_candidate_rejected": True, "repeat_suppressed": True,
    }
    measured = {"source_process", "volume_serial", "raw_payload", "compressed_payload", "generation", "idle_copy_steps"}
    require(type(report) is dict, "RAM handoff report must be an object")
    external = bool(set(report) & EXTERNAL)
    require(not require_external or external, "live RAM campaign requires an external client")
    require(set(report) == set(exact) | measured | (EXTERNAL if external else set()),
            "unexpected RAM handoff report fields")
    if external:
        require(report["source_protocol"] == "external-client", "unknown RAM client protocol")
        integer(report, "client_process", 1, 2**32 - 1)
        require(report["client_process"] != report["source_process"], "RAM source was its own client")
        for key in ("host_self_io_rejected", "client_flush_callback_observed"):
            require(type(report[key]) is bool and report[key], "unobserved RAM client/flush claim")
    for key, value in exact.items():
        require(type(report[key]) is type(value) and report[key] == value, f"invalid {key}")
    for key in ("source_process", "volume_serial"):
        integer(report, key, 1, 2**32 - 1)
    integer(report, "idle_copy_steps", 2, 256)
    integer(report, "raw_payload", 65536, CAP)
    integer(report, "compressed_payload", 1, report["raw_payload"] - 1)
    integer(report, "generation", 1, 2**63 - 1)
    return report

RETIREMENT_FIELDS = {"schema", "commit", "source_process", "client_process", "units_per_batch", "retired_bytes",
                     "fences", "image_bytes", "uncontended_client_read_ns", "admission", "cpu_verified",
                     "source_retired", "payload_digest", "turns"}
SOURCE_TIMING_FIELDS = ("first_flush_ns", "second_flush_ns", "owner_turn_ns", "wait_lower_bound_ns")
RETIREMENT_TURN_FIELDS = {*SOURCE_TIMING_FIELDS, "client_read_ns"}
RETIREMENT_RECEIPT = struct.Struct("<12Q")
RETIREMENT_LOAD_READS = 128
RETIREMENT_LOAD_SCHEDULE = struct.Struct("<2Q")
RETIREMENT_LOAD_OWNER = struct.Struct("<40s23Q")
RETIREMENT_LOAD_CLIENT = struct.Struct(f"<40s64s{7 + 3 * RETIREMENT_LOAD_READS}Q")
RETIREMENT_MIXED_CLIENT = struct.Struct("<15Q")
RETIREMENT_WRITE_OWNER = struct.Struct("<40s19Q")
RETIREMENT_WRITE_CLIENT = struct.Struct("<40s64s14Q")
RETIREMENT_PRESSURE_OWNER = struct.Struct("<40s11Q")
RETIREMENT_PRESSURE_CLIENT = struct.Struct("<40s64s9Q")
RETIREMENT_PRESSURE_CLOSE_OWNER = struct.Struct("<40s6Q")
RETIREMENT_PRESSURE_CLOSE_CLIENT = struct.Struct("<40s4Q")
REAPER_PRESSURE_OWNER = struct.Struct("<40s11Q")
REAPER_PRESSURE_CLIENT = struct.Struct("<40s64s5Q")
REAPER_PRESSURE_ARRIVAL_OWNER = struct.Struct("<40s10Q")
REAPER_PRESSURE_ARRIVAL_CLIENT = struct.Struct("<40s5Q")
REAPER_PRESSURE_UNCACHED_CLIENT = struct.Struct("<40s7Q")
RETIREMENT_MIXED_EPOCHS = 3
RETIREMENT_MIXED_READ_SPLIT = RETIREMENT_LOAD_READS // 2

def retirement_record(path: Path, layout: struct.Struct) -> tuple:
    require(regular(path).st_size == layout.size, "retirement source receipt size")
    with path.open("rb") as stream:
        data = stream.read(layout.size + 1)
    require(len(data) == layout.size, "retirement source receipt changed")
    return layout.unpack(data)

def retired_fixture(fixture: Path, image_bytes: int) -> None:
    require(regular(fixture / "dense-retirement.flfs").st_size == image_bytes, "retirement file extent changed")
    try:
        (fixture / "mount").lstat()
    except FileNotFoundError:
        return
    raise ValueError("retirement mount cleanup incomplete")

def validate_retirement_pair(reports: list[dict], commit: str) -> dict:
    require(SHA.fullmatch(commit) is not None and len(reports) == 2, "expected two source-bound retirement arms")
    for report in reports:
        require(type(report) is dict and set(report) == RETIREMENT_FIELDS, "incomplete retirement report")
        integer(report, "schema", 1, 1)
        require(report["commit"] == commit and report["admission"] == "fixture", "wrong retirement source or admission")
        require(report["cpu_verified"] is True and report["source_retired"] is True,
                "unverified retirement bytes or source exit")
        digest = report["payload_digest"]
        require(type(digest) is str and HEX.fullmatch(digest) is not None and digest != "0" * 64,
                "invalid retirement payload digest")
        for key in ("source_process", "client_process"):
            integer(report, key, 1, 2**32 - 1)
        integer(report, "units_per_batch", 1, 2)
        integer(report, "retired_bytes", 2 * 65536, 2 * 65536)
        integer(report, "image_bytes", report["retired_bytes"], CAP)
        integer(report, "uncontended_client_read_ns", 1, 2**63 - 1)
        count = 2 // report["units_per_batch"]
        integer(report, "fences", 2 * count, 2 * count)
        turns = report["turns"]
        require(type(turns) is list and len(turns) == count, "partial retirement turns")
        for turn in turns:
            require(type(turn) is dict and set(turn) == RETIREMENT_TURN_FIELDS,
                    "incomplete retirement timing")
            for key in turn:
                integer(turn, key, 1, 2**63 - 1)
            first, second, owner, wait = (turn[key] for key in SOURCE_TIMING_FIELDS)
            require(first <= wait <= turn["client_read_ns"] and wait + second <= owner,
                    "retirement timing does not fit its own callback and fences")
    one, grouped = sorted(reports, key=lambda report: report["units_per_batch"])
    require(one["units_per_batch"] == 1 and grouped["units_per_batch"] == 2, "missing one-unit or grouped arm")
    require(one["source_process"] != grouped["source_process"] and
            one["client_process"] == grouped["client_process"] and
            one["client_process"] not in (one["source_process"], grouped["source_process"]), "retirement actor mismatch")
    require(one["image_bytes"] == grouped["image_bytes"], "retirement arms used different file extents")
    require(one["payload_digest"] == grouped["payload_digest"], "retirement arms used different payload bytes")
    return {"schema": 1, "commit": commit, "profile": "dense-retirement", "complete": True, "arms": [one, grouped]}

def read_retirement_pair(root: Path, commit: str) -> dict:
    fixtures = sorted(root.glob("flitzfs-retirement-probe-*"))
    require(len(fixtures) == 2, "exactly two mounted retirement fixtures required")
    for fixture in fixtures:
        owned_fixture(root, fixture)
    reports = [read_report(fixture / "dense-retirement.json") for fixture in fixtures]
    result = validate_retirement_pair(reports, commit)
    for fixture, report in zip(fixtures, reports, strict=True):
        require(fixture.name == f"flitzfs-retirement-probe-{report['source_process']}", "retirement fixture process binding")
        retired_fixture(fixture, report["image_bytes"])
        timing = tuple(turn[key] for turn in report["turns"] for key in SOURCE_TIMING_FIELDS)
        header = (report["units_per_batch"], report["retired_bytes"], report["fences"], report["image_bytes"])
        expected = header + timing + (0,) * (8 - len(timing))
        require(retirement_record(fixture / "dense-retirement.bin", RETIREMENT_RECEIPT) == expected,
                "retirement timing differs from its source receipt")
    return result

def retirement_percentiles(samples: list[int], frequency: int) -> dict:
    ordered = sorted(samples)
    count = len(ordered)
    result = {f"p{rank}_ns": ordered[(rank * count + 99) // 100 - 1] * 10**9 // frequency
              for rank in (50, 95, 99)}
    result["max_ns"] = ordered[-1] * 10**9 // frequency
    return result

def read_retirement_load_arm(root: Path, fixture: Path, commit: str, *, mixed: bool = False) -> dict:
    owned_fixture(root, fixture)
    (owner_commit, schema, source, client, units, retired, image_bytes, scan_turns, scan_work,
     busy_turns, origin, frequency, *owner) = retirement_record(fixture / "retirement-load-owner.bin", RETIREMENT_LOAD_OWNER)
    (client_commit, digest, client_schema, client_source, observer, client_units, observed_size,
     observed_origin, observed_frequency, *reads) = retirement_record(fixture / "retirement-load-client.bin", RETIREMENT_LOAD_CLIENT)
    require(owner_commit == client_commit == commit.encode("ascii") and schema == client_schema == 1,
            "mounted load source identity or schema mismatch")
    require(0 < source < 2**32 and 0 < client < 2**32 and source != client and
            (client_source, observer, client_units) == (source, client, units), "mounted load client identity mismatch")
    kind = "mixed" if mixed else "load"
    require(fixture.name == f"flitzfs-retirement-{kind}-{source}", "mounted load fixture process binding")
    require(units in (0, 1, 2) and retired == (2 * 65536 if units else 0), "mounted load retirement capacity mismatch")
    require(0 < image_bytes <= CAP and 0 < observed_size <= CAP and (mixed or image_bytes == observed_size),
            "mounted load image extent mismatch")
    retired_fixture(fixture, observed_size)
    digest = digest.decode("ascii")
    require(HEX.fullmatch(digest) is not None and digest != "0" * 64, "mounted load recovered payload digest")
    schedule = retirement_record(fixture / "retirement-load-schedule.bin", RETIREMENT_LOAD_SCHEDULE)
    require((origin, frequency) == (observed_origin, observed_frequency) == schedule and
            origin > 0 and 1000 <= frequency <= 10**9, "mounted load schedule mismatch")

    batches = 2 // units if units else 0
    require(0 <= scan_turns <= 64 * batches and scan_work <= 8 * scan_turns and
            (scan_work > 0 if batches else busy_turns == 0), "mounted load scan counter mismatch")
    require(not any(owner[6*batches:]), "unexpected mounted load owner turn")
    windows, fences = [], []
    previous_turn = origin
    for i in range(batches):
        begin, end, first, first_end, second, second_end = owner[6*i:6*(i+1)]
        require(previous_turn <= begin <= first < first_end <= second < second_end <= end,
                "mounted load fences fall outside their own turn")
        windows.append((begin, end))
        fences.extend((first_end - first, second_end - second))
        previous_turn = end

    write_summary = {}
    if mixed:
        version, epoch, position, checkpoint, sequence, *writes = retirement_record(
            fixture / "retirement-mixed-client.bin", RETIREMENT_MIXED_CLIENT)
        require(version == 1 and epoch < RETIREMENT_MIXED_EPOCHS and position < 3 and units == (epoch + position) % 3,
                "mounted mixed load order mismatch")
        require(0 < checkpoint < 2**63 and 0 < sequence < 2**63, "missing fresh writable recovery")
        write_due = origin + RETIREMENT_MIXED_READ_SPLIT * (frequency // 1000)
        boundary = RETIREMENT_MIXED_READ_SPLIT * 3
        previous = max(write_due, previous_turn, reads[boundary - 1])
        write_intervals = []
        for i in range(2):
            offset, begin, end, flush, flush_end = writes[5*i:5*(i+1)]
            require(offset == i * 4096 and previous <= begin < end <= flush < flush_end,
                    "mounted mixed write missed its scheduled or acknowledged phase")
            previous = flush_end
            write_intervals.append({"offset": offset, "write_file_ns": (end - begin) * 10**9 // frequency,
                                    "flush_ns": (flush_end - flush) * 10**9 // frequency})
        require(previous <= reads[boundary + 1], "mounted mixed read resumed before the write burst flushed")
        write_summary = {"epoch": epoch, "position": position, "image_bytes_before_writes": image_bytes,
                         "writes": write_intervals, "recovered_checkpoint": checkpoint,
                         "recovered_sequence": sequence, "scheduled_origin_tick": origin,
                         "write_burst_scheduled_to_completion_ns": (previous - write_due) * 10**9 // frequency}

    queue, io, response = [], [], []
    overlapping_reads = 0
    previous_read = origin
    for i in range(RETIREMENT_LOAD_READS):
        offset, issued, completed = reads[3*i:3*(i+1)]
        due = origin + i * (frequency // 1000)
        require(offset == (i % 2) * 4096 and max(previous_read, due) <= issued < completed,
                "mounted load read missed its frozen order or timing")
        queue.append(issued - due)
        io.append(completed - issued)
        response.append(completed - due)
        overlapping_reads += any(issued < end and completed > begin for begin, end in windows)
        previous_read = completed
    if mixed:
        write_summary["last_read_completion_tick"] = previous_read

    return {"source_process": source, "client_process": client, "units_per_batch": units,
            "retired_bytes": retired, "image_bytes": observed_size, "payload_digest": digest,
            "counter_frequency": frequency, "requests": RETIREMENT_LOAD_READS,
            "overlapping_reads": overlapping_reads, "scan_turns": scan_turns, "scan_work": scan_work,
            "busy_turns": busy_turns, "fences": len(fences), "flush_total_ns": sum(fences)*10**9//frequency,
            "owner_total_ns": sum(end - begin for begin, end in windows)*10**9//frequency,
            "issue_lateness": retirement_percentiles(queue, frequency),
            "read_file": retirement_percentiles(io, frequency),
            "scheduled_to_completion": retirement_percentiles(response, frequency), **write_summary}

def read_retirement_load(root: Path, commit: str) -> dict:
    require(SHA.fullmatch(commit) is not None, "invalid mounted load source")
    fixtures = sorted(root.glob("flitzfs-retirement-load-*"))
    require(len(fixtures) == 3, "exactly three mounted load fixtures required")
    arms = sorted((read_retirement_load_arm(root, fixture, commit) for fixture in fixtures),
                  key=lambda arm: arm["units_per_batch"])
    require([arm["units_per_batch"] for arm in arms] == [0, 1, 2], "missing mounted load control or retirement arm")
    require(all(len({arm[key] for arm in arms}) == 1 for key in
                ("client_process", "image_bytes", "payload_digest", "counter_frequency")), "mounted load arms differ")
    return {"schema": 1, "commit": commit, "profile": "dense-retirement-load", "complete": True, "arms": arms}

def read_retirement_mixed(root: Path, commit: str) -> dict:
    require(SHA.fullmatch(commit) is not None, "invalid mounted mixed load source")
    fixtures = sorted(root.glob("flitzfs-retirement-mixed-*"))
    require(len(fixtures) == 3 * RETIREMENT_MIXED_EPOCHS, "exactly three mounted mixed load arms per epoch required")
    arms = sorted((read_retirement_load_arm(root, fixture, commit, mixed=True) for fixture in fixtures),
                  key=lambda arm: (arm["epoch"], arm["position"]))
    require([(arm["epoch"], arm["position"]) for arm in arms] ==
            [(epoch, position) for epoch in range(RETIREMENT_MIXED_EPOCHS) for position in range(3)],
            "missing mounted mixed load position")
    require(len({arm["client_process"] for arm in arms}) == 1, "mounted mixed load arms used different clients")
    require(len({arm["counter_frequency"] for arm in arms}) == 1 and
            all(before["last_read_completion_tick"] < after["scheduled_origin_tick"]
                for before, after in zip(arms, arms[1:])), "mounted mixed arms did not follow the observed order")
    require(len({arms[start]["payload_digest"] for start in range(0, len(arms), 3)}) == RETIREMENT_MIXED_EPOCHS,
            "mounted mixed epochs reused the final payload")
    for start in range(0, len(arms), 3):
        group = arms[start:start+3]
        require(all(len({arm[key] for arm in group}) == 1 for key in
                    ("image_bytes_before_writes", "payload_digest", "recovered_sequence")),
                "mounted mixed load arms differ")
    return {"schema": 1, "commit": commit, "profile": "dense-retirement-mixed", "complete": True, "arms": arms}

def read_retirement_write_arm(root: Path, fixture: Path, commit: str) -> dict:
    owned_fixture(root, fixture)
    (owner_commit, schema, source, client, units, retired, before, frequency, fences, callbacks,
     turn_begin, turn_end, first, first_end, second, second_end, released, queued,
     callback_begin, callback_end) = retirement_record(fixture / "retirement-write-owner.bin", RETIREMENT_WRITE_OWNER)
    (client_commit, digest, client_schema, client_source, observer, client_units, observed_frequency,
     extent, checkpoint, sequence, offset, written, begin, end, flush, flush_end) = retirement_record(
         fixture / "retirement-write-client.bin", RETIREMENT_WRITE_CLIENT)
    require(owner_commit == client_commit == commit.encode("ascii") and schema == client_schema == 1,
            "mounted aligned write commit or schema mismatch")
    require(0 < source < 2**32 and 0 < client < 2**32 and source != client and
            (client_source, observer, client_units) == (source, client, units) and
            fixture.name == f"flitzfs-retirement-write-{source}", "mounted aligned write actor mismatch")
    require(units in (0, 1, 2) and retired == (2 * 65536 if units else 0) and fences == (4 // units if units else 0),
            "mounted aligned write retirement capacity mismatch")
    require(1000 <= frequency <= 10**9 and observed_frequency == frequency and callbacks > 0 and
            0 < before <= CAP and 0 < extent <= CAP and 0 < checkpoint < 2**63 and 0 < sequence < 2**63,
            "mounted aligned write recovery or clock mismatch")
    require(offset == 0 and written == 4096 and 0 < released <= begin <= callback_begin < callback_end <= end <= flush < flush_end,
            "mounted aligned write was not delivered and explicitly flushed")
    if units:
        require(0 < turn_begin <= released and callback_begin <= queued <= first < first_end <= second < second_end and
                second_end <= turn_end and second_end <= callback_end,
                "mounted write did not remain queued through both retirement fences")
    else:
        require(not any((turn_begin, turn_end, first, first_end, second, second_end, queued)),
                "foreground-only write reported a retirement turn")
    digest = digest.decode("ascii")
    require(HEX.fullmatch(digest) is not None and digest != "0" * 64, "mounted aligned write payload digest")
    retired_fixture(fixture, extent)
    def ns(ticks: int) -> int:
        return ticks * 10**9 // frequency
    return {"source_process": source, "client_process": client, "units_per_batch": units,
            "counter_frequency": frequency, "retired_bytes": retired, "image_bytes_before_write": before,
            "image_bytes": extent, "payload_digest": digest, "recovered_checkpoint": checkpoint,
            "recovered_sequence": sequence, "retirement_fences": fences, "acknowledged_bytes": written,
            "provider_first_flush_ns": ns(first_end - first), "provider_second_flush_ns": ns(second_end - second),
            "write_file_ns": ns(end - begin), "explicit_flush_ns": ns(flush_end - flush),
            "queued_through_fences_ns": ns(second_end - queued) if units else 0,
            "released_tick": released, "acknowledged_tick": flush_end}

def read_retirement_write(root: Path, commit: str) -> dict:
    require(SHA.fullmatch(commit) is not None, "invalid mounted aligned write source")
    fixtures = sorted(root.glob("flitzfs-retirement-write-*"))
    require(len(fixtures) == 3, "exactly three mounted aligned write fixtures required")
    arms = sorted((read_retirement_write_arm(root, fixture, commit) for fixture in fixtures),
                  key=lambda arm: arm["units_per_batch"])
    require([arm["units_per_batch"] for arm in arms] == [0, 1, 2], "missing mounted aligned write control or retirement arm")
    require(all(len({arm[key] for arm in arms}) == 1 for key in ("client_process", "counter_frequency",
                "image_bytes_before_write", "payload_digest", "recovered_sequence")) and
            all(before["acknowledged_tick"] < after["released_tick"] for before, after in zip(arms, arms[1:])),
            "mounted aligned write arms differ or ran out of order")
    return {"schema": 1, "commit": commit, "profile": "dense-retirement-write", "complete": True, "arms": arms}

def read_retirement_pressure_arm(root: Path, fixture: Path, commit: str) -> dict:
    owned_fixture(root, fixture)
    (owner_commit, source, client, units, ceiling, before, retired, fences, remaining, refusals, sequence,
     callbacks) = retirement_record(fixture / "retirement-pressure-owner.bin", RETIREMENT_PRESSURE_OWNER)
    (client_commit, digest, actor, observer, client_units, eof, checkpoint, recovered, first_error, second_error,
     acknowledged) = retirement_record(fixture / "retirement-pressure-client.bin", RETIREMENT_PRESSURE_CLIENT)
    require(owner_commit == client_commit == commit.encode("ascii"), "mounted pressure commit mismatch")
    require((actor, observer, client_units) == (source, client, units) and source != client and
            0 < source < 2**32 and 0 < client < 2**32 and fixture.name == f"flitzfs-retirement-pressure-{source}",
            "mounted pressure actor mismatch")
    require(units in (0, 1, 2, 4) and 0 < ceiling <= eof <= CAP and ceiling % 65536 == 0 and
            before == 131072 and retired == units * 65536 and remaining == max(0, before - retired) and
            fences == (2 if units else 0), "mounted pressure retirement capacity mismatch")
    funded = units >= 2
    require(0 < first_error < 2**32 and second_error == (0 if funded else first_error) and
            acknowledged == (4096 if funded else 0) and refusals == (1 if funded else 2),
            "mounted pressure refusal and acknowledgement mismatch")
    require(sequence == recovered and 0 < recovered < 2**63 and 0 < checkpoint < 2**63 and
            callbacks >= (2 if funded else 1), "mounted pressure flush or recovery mismatch")
    digest = digest.decode("ascii")
    require(HEX.fullmatch(digest) is not None and digest != "0" * 64, "mounted pressure payload digest")
    retired_fixture(fixture, eof)
    result = {"source_process": source, "client_process": client, "units": units, "provider_ceiling": ceiling,
              "initial_shortfall": before, "retired_bytes": retired, "retirement_fences": fences,
              "remaining_shortfall": remaining, "refusals": refusals, "first_error": first_error,
              "second_error": second_error, "acknowledged_bytes": acknowledged, "reopened_eof": eof,
              "recovered_checkpoint": checkpoint, "recovered_sequence": recovered, "payload_digest": digest,
              "flush_callbacks": callbacks}
    close_owner = fixture / "retirement-pressure-close-owner.bin"
    close_client = fixture / "retirement-pressure-close-client.bin"
    if units == 4:
        (owner_sha, owner_pid, client_pid, before_write, before_change, after_write, after_change) = retirement_record(
            close_owner, RETIREMENT_PRESSURE_CLOSE_OWNER)
        (client_sha, actor_pid, observer_pid, reopened_write, reopened_change) = retirement_record(
            close_client, RETIREMENT_PRESSURE_CLOSE_CLIENT)
        require((owner_sha, owner_pid, client_pid) == (owner_commit, source, client) and
                (client_sha, actor_pid, observer_pid) == (client_commit, source, client),
                "mounted pressure Cleanup actor mismatch")
        require(eof == ceiling and 0 < before_write < after_write < 2**63 and
                0 < before_change < after_change < 2**63 and after_write == after_change and
                (after_write, after_change) == (reopened_write, reopened_change),
                "mounted pressure Cleanup changed the ceiling or did not recover the published timestamps")
        result["cleanup"] = {"before_write": before_write, "before_change": before_change,
                             "after_write": after_write, "after_change": after_change}
    else:
        require(not close_owner.exists() and not close_client.exists(), "unexpected mounted pressure Cleanup receipt")
    return result

def read_retirement_pressure(root: Path, commit: str, *, require_cleanup: bool = False) -> dict:
    require(SHA.fullmatch(commit) is not None, "invalid mounted pressure source")
    fixtures = sorted(root.glob("flitzfs-retirement-pressure-*"))
    with_cleanup = require_cleanup or len(fixtures) == 4
    expected_units = [0, 1, 2, 4] if with_cleanup else [0, 1, 2]
    require(len(fixtures) == len(expected_units), "four mounted pressure fixtures with Cleanup required" if with_cleanup
            else "exactly three mounted pressure fixtures required")
    arms = sorted((read_retirement_pressure_arm(root, fixture, commit) for fixture in fixtures), key=lambda arm: arm["units"])
    require([arm["units"] for arm in arms] == expected_units and
            all(len({arm[key] for arm in arms}) == 1 for key in ("client_process", "provider_ceiling", "first_error")),
            "mounted pressure arms do not share their initial control")
    require(arms[0]["payload_digest"] == arms[1]["payload_digest"] != arms[2]["payload_digest"] and
            all(arm["payload_digest"] == arms[2]["payload_digest"] for arm in arms[3:]),
            "mounted pressure arms recovered inconsistent payloads")
    return {"schema": 2 if with_cleanup else 1, "commit": commit, "profile": "dense-retirement-pressure",
            "complete": True, "arms": arms}

def read_reaper_pressure(root: Path, commit: str, *, require_arrival: bool = False, require_repeat: bool = False) -> dict:
    require(SHA.fullmatch(commit) is not None, "invalid mounted reaper source")
    fixtures = list(root.glob("flitzfs-reaper-pressure-*"))
    require(len(fixtures) == 1, "exactly one mounted reaper fixture required")
    fixture = fixtures[0]
    owned_fixture(root, fixture)
    (owner_commit, source, client, ceiling, queued, batches, shortfall, retired, fences,
     pinned, refusals, sequence) = retirement_record(fixture / "reaper-pressure-owner.bin", REAPER_PRESSURE_OWNER)
    (client_commit, digest, recovered_source, recovered_client, eof, checkpoint,
     recovered) = retirement_record(fixture / "reaper-pressure-client.bin", REAPER_PRESSURE_CLIENT)
    require(owner_commit == client_commit == commit.encode("ascii"), "mounted reaper commit mismatch")
    require(0 < source < 2**32 and 0 < client < 2**32 and source != client and
            fixture.name == f"flitzfs-reaper-pressure-{source}" and
            (source, client) == (recovered_source, recovered_client), "mounted reaper actor mismatch")
    require(0 < ceiling == eof <= REAPER_CAP and ceiling % 65536 == 0 and
            0 < shortfall <= retired <= ceiling and shortfall % 65536 == 0 and retired == shortfall * batches,
            "mounted reaper capacity mismatch")
    require((queued, batches, fences, pinned, refusals) == (3, 7, 2, 1, 2), "mounted reaper work mismatch")
    require(0 < sequence == recovered < 2**63 and 0 < checkpoint < 2**63, "mounted reaper recovery checkpoint mismatch")
    digest = digest.decode("ascii")
    require(HEX.fullmatch(digest) is not None and digest != "0" * 64, "mounted reaper payload digest")
    retired_fixture(fixture, eof)
    result = {"schema": 1, "commit": commit, "profile": "dense-reaper-pressure", "complete": True,
              "source_process": source, "client_process": client, "provider_ceiling": ceiling,
              "queued_inodes": queued, "reaped_batches": batches, "initial_shortfall": shortfall,
              "retired_bytes": retired, "retirement_fences": fences, "pinned_deferrals": pinned,
              "provider_refusals": refusals, "recovered_checkpoint": checkpoint,
              "recovered_sequence": recovered, "payload_digest": digest}
    arrival_owner = fixture / "reaper-pressure-arrival-owner.bin"
    arrival_client = fixture / "reaper-pressure-arrival-client.bin"
    repeat_owner = fixture / "reaper-pressure-repeat-owner.bin"
    repeat_client = fixture / "reaper-pressure-repeat-client.bin"
    repeated = require_repeat or repeat_owner.exists() or repeat_client.exists()

    def read_arrival(owner_path: Path, client_path: Path) -> dict:
        require(owner_path.exists() and client_path.exists(), "mounted reaper arrival receipts missing")
        (sha, owner, client_id, frequency, released, waiting, sample_end, quote_return,
         waiting_inodes, inspected, minimum) = retirement_record(owner_path, REAPER_PRESSURE_ARRIVAL_OWNER)
        layout = REAPER_PRESSURE_UNCACHED_CLIENT if repeated else REAPER_PRESSURE_ARRIVAL_CLIENT
        (client_sha, client_owner, observed_client, client_frequency, begin,
         end, *read_range) = retirement_record(client_path, layout)
        require((sha, owner, client_id) == (client_sha, client_owner, observed_client) == (owner_commit, source, client),
                "mounted reaper arrival actor mismatch")
        require(frequency == client_frequency and 1000 <= frequency <= 10**9 and
                0 < released <= begin <= waiting <= sample_end <= end and sample_end <= quote_return and end > begin,
                "mounted reaper foreground interval mismatch")
        require((waiting_inodes, inspected, minimum) == (queued, 0, queued), "mounted reaper quote did not yield its queue")
        foreground = {"frequency": frequency, "released": released, "queued": waiting,
                      "sample_end": sample_end, "quote_return": quote_return,
                      "client_begin": begin, "client_end": end, "inspected_inodes": inspected,
                      "remaining_batches_lower_bound": minimum}
        if read_range:
            foreground["offset"], foreground["read_bytes"] = read_range
        return foreground

    if require_arrival or repeated or arrival_owner.exists() or arrival_client.exists():
        result["schema"] = 2
        first = read_arrival(arrival_owner, arrival_client)
        result["foreground"] = first
        if repeated:
            second = read_arrival(repeat_owner, repeat_client)
            require(first["frequency"] == second["frequency"] and
                    max(first["client_end"], first["quote_return"]) <= second["released"],
                    "mounted reaper repeated foreground interval mismatch")
            require((first["offset"], first["read_bytes"], second["offset"], second["read_bytes"]) == (0, 4096, 4096, 4096),
                    "mounted reaper repeated foreground range mismatch")
            result["schema"] = 3
            result["repeat_foreground"] = second
    return result

def main() -> None:
    parser = argparse.ArgumentParser()
    parser.add_argument("--profile", choices=sorted(PROFILES | {"ram-handoff", "dense-retirement", "dense-retirement-load",
                                                               "dense-retirement-mixed", "dense-retirement-write",
                                                               "dense-retirement-pressure", "dense-reaper-pressure"}), required=True)
    args = parser.parse_args()
    require(os.name == "nt", "native Windows support required")
    root = Path(os.environ["RUNNER_TEMP"]).resolve(strict=True)
    if args.profile == "dense-reaper-pressure":
        result = read_reaper_pressure(root, os.environ["GITHUB_SHA"], require_repeat=True)
        print("Windows dense reaper pressure reconciliation: " + json.dumps(result, sort_keys=True))
        return
    if args.profile == "dense-retirement-pressure":
        result = read_retirement_pressure(root, os.environ["GITHUB_SHA"], require_cleanup=True)
        print("Windows dense retirement pressure reconciliation: " + json.dumps(result, sort_keys=True))
        return
    if args.profile == "dense-retirement-write":
        result = read_retirement_write(root, os.environ["GITHUB_SHA"])
        print("Windows dense retirement aligned write reconciliation: " + json.dumps(result, sort_keys=True))
        return
    if args.profile == "dense-retirement-mixed":
        result = read_retirement_mixed(root, os.environ["GITHUB_SHA"])
        print("Windows dense retirement mixed reconciliation: " + json.dumps(result, sort_keys=True))
        return
    if args.profile == "dense-retirement-load":
        result = read_retirement_load(root, os.environ["GITHUB_SHA"])
        print("Windows dense retirement load reconciliation: " + json.dumps(result, sort_keys=True))
        return
    if args.profile == "dense-retirement":
        result = read_retirement_pair(root, os.environ["GITHUB_SHA"])
        print("Windows dense retirement reconciliation: " + json.dumps(result, sort_keys=True))
        return
    fixtures = list(root.glob("flitzfs-write-probe-*"))
    require(len(fixtures) == 1, "exactly one owned writable fixture required")
    fixture = fixtures[0]
    owned_fixture(root, fixture)
    if args.profile == "ram-handoff":
        require({entry.name for entry in fixture.iterdir()} == {"ram-handoff.json"},
                "RAM fixture contains an image, mount or unexpected output")
        report = read_report(fixture / "ram-handoff.json")
        report = validate_ram_report(report, os.environ["GITHUB_SHA"], require_external=True)
        require(fixture.name == f"flitzfs-write-probe-{report['source_process']}", "fixture process binding")
        print("Windows RAM handoff reconciliation: " + json.dumps(report, sort_keys=True))
        return
    names = ("write.json", "verify.json") if args.profile == "basic" else ("state.json", "state-verify.json")
    if args.profile in RESTART:
        source, continued = read_restart_records(fixture / names[0])
        final = read_report(fixture / names[1])
        reports = [source, final]
        result = validate_continuation(source, continued, final, args.profile, os.environ["GITHUB_SHA"],
                                       require_external=args.profile in EXTERNAL_PROFILES)
    else:
        reports = [read_report(fixture / name) for name in names]
        result = validate_pair(*reports, args.profile, os.environ["GITHUB_SHA"],
                               require_external=args.profile in EXTERNAL_PROFILES)
    require(fixture.name == f"flitzfs-write-probe-{reports[0]['source_process']}", "fixture process binding")
    image_bytes = regular(fixture / "native.fltx").st_size
    require(image_bytes == result["image_bytes"] and image_bytes
            + sum((fixture / name).stat().st_size for name in names) <= CAP + 2 * REPORT_CAP,
            "image/aggregate byte budget")
    print("Windows writable reconciliation: " + json.dumps(result, sort_keys=True))

if __name__ == "__main__":
    main()
