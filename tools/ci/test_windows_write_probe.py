#!/usr/bin/env python3
"""Reject mismatched/partial writable checkpoint evidence before mounted trials."""
from copy import deepcopy
from io import BytesIO
import json
from pathlib import Path
import struct
from tempfile import TemporaryDirectory
from types import SimpleNamespace
import unittest
from unittest.mock import patch
from verify_windows_write_probe import (read_report, read_restart_records, validate_pair,
                                        validate_continuation, validate_ram_report, unique_object,
                                        validate_retirement_pair, read_retirement_pair, read_retirement_load,
                                        read_retirement_mixed, read_retirement_write, read_retirement_pressure,
                                        read_reaper_pressure)

COMMIT = "a" * 40
def reports(profile):
    basic = profile == "basic"
    size, inode, count = {"basic": (7001, 2, 1), "mutations": (89, 2, 2),
                          "delete": (37, 3, 1), "crash": (7001, 2, 1)}[profile]
    a = dict(schema=1 if basic else 2, phase="write" if basic else "ack" if profile == "crash" else "state",
             commit=COMMIT, source_process=17, observer_process=17, user_bytes=size, inode=inode,
             namespace_sequence=9, generation=18, image_bytes=1966080, image_cap=4194304,
             contexts=1 if profile == "crash" else 0, explicit_flush_observed=True,
             cpu_verified=True, dispatcher_stopped=profile != "crash", gpu=False)
    if not basic:
        a.update(profile=profile, file_count=count, creation_time=100, last_access_time=100,
                 last_write_time=100, change_time=100, attributes=32, reservation=8192,
                 data_digest="1" * 64, security_digest="2" * 64,
                 keep_digest=("3" if profile == "mutations" else "0") * 64)
    b = deepcopy(a);b.update(phase="verify", observer_process=18, contexts=0,
                             explicit_flush_observed=False, dispatcher_stopped=False)
    return a, b

def retirement_reports():
    one = dict(schema=1, commit=COMMIT, source_process=51, client_process=43, units_per_batch=1,
               retired_bytes=131072, fences=4, image_bytes=2752512, uncontended_client_read_ns=700,
               admission="fixture", cpu_verified=True, source_retired=True, payload_digest="2" * 64,
               turns=[dict(first_flush_ns=100, second_flush_ns=120, owner_turn_ns=900,
                           wait_lower_bound_ns=350, client_read_ns=480),
                      dict(first_flush_ns=110, second_flush_ns=140, owner_turn_ns=1000,
                           wait_lower_bound_ns=500, client_read_ns=950)])
    grouped = deepcopy(one)
    grouped.update(source_process=52, units_per_batch=2, fences=2, turns=one["turns"][:1])
    return [one, deepcopy(grouped)]

def retirement_load_fixtures(root, *, mixed=False):
    kind = "mixed" if mixed else "load"
    for arm in range(9 if mixed else 3):
        epoch, position = divmod(arm, 3)
        units = (epoch + position) % 3
        source, client, size = 51 + arm, 43, 2752512
        fixture = root / f"flitzfs-retirement-{kind}-{source}"
        fixture.mkdir()
        observed_size = size + (65536 * (2 - units) if mixed else 0)
        with (fixture / "dense-retirement.flfs").open("xb") as image:
            image.truncate(observed_size)
        origin, frequency = 331000 + arm * 200000, 1000000
        values = [1, source, client, units, 2 * 65536 if units else 0, size,
                  2 if units else 0, 7 if units else 0, 1 if units else 0, origin, frequency]
        windows = []
        for batch in range(2 // units if units else 0):
            start = origin + batch * 1000
            windows.extend((start, start + 40, start + 8, start + 12, start + 20, start + 30))
        reads = []
        for i in range(128):
            delay = 101 if i == 127 else 7
            if mixed and i == 64:delay = 173
            issued = origin + i * 1000 + delay
            reads.extend(((i % 2) * 4096, issued, issued + 20))
        (fixture / "retirement-load-schedule.bin").write_bytes(struct.pack("<2Q", origin, frequency))
        (fixture / "retirement-load-owner.bin").write_bytes(
            struct.pack("<40s23Q", COMMIT.encode(), *values, *windows, *([0] * (12 - len(windows)))))
        (fixture / "retirement-load-client.bin").write_bytes(
            struct.pack("<40s64s391Q", COMMIT.encode(), str(2+epoch).encode() * 64, 1, source, client, units, observed_size,
                        origin, frequency, *reads))
        if mixed:
            due = origin + 64000
            (fixture / "retirement-mixed-client.bin").write_bytes(struct.pack(
                "<15Q", 1, epoch, position, 131, 79, 0, due + 10, due + 40, due + 45, due + 60,
                4096, due + 70, due + 100, due + 105, due + 150))

def retirement_write_fixtures(root):
    for units in range(3):
        source, client, size = 51 + units, 43, 2752512
        fixture = root / f"flitzfs-retirement-write-{source}"
        fixture.mkdir()
        extent = size + (65536 if units == 0 else 0)
        with (fixture / "dense-retirement.flfs").open("xb") as image:
            image.truncate(extent)
        start, frequency = 1500 + units * 1000, 1000000
        turn = [start, start + 90, start + 20, start + 30, start + 41, start + 57] if units else [0] * 6
        (fixture / "retirement-write-owner.bin").write_bytes(struct.pack(
            "<40s19Q", COMMIT.encode(), 1, source, client, units, 131072 if units else 0, size,
            frequency, 4 // units if units else 0, 1, *turn, start + 5, start + 14 if units else 0,
            start + 10, start + 74))
        (fixture / "retirement-write-client.bin").write_bytes(struct.pack(
            "<40s64s14Q", COMMIT.encode(), b"2" * 64, 1, source, client, units, frequency, extent,
            94, 19, 0, 4096, start + 7, start + 79, start + 80, start + 95))

def retirement_pressure_fixtures(root, *, cleanup=False):
    for units in ((0, 1, 2, 4) if cleanup else (0, 1, 2)):
        source, client, ceiling = 51 + units, 43, 2883584
        fixture = root / f"flitzfs-retirement-pressure-{source}"
        fixture.mkdir()
        funded = units >= 2
        eof, sequence = (ceiling if units == 4 else ceiling + 65536), 19 + funded
        with (fixture / "dense-retirement.flfs").open("xb") as image:
            image.truncate(eof)
        (fixture / "retirement-pressure-owner.bin").write_bytes(struct.pack(
            "<40s11Q", COMMIT.encode(), source, client, units, ceiling, 131072, units * 65536, 2 if units else 0,
            max(0, 2 - units) * 65536, 1 if funded else 2, sequence, 2 if funded else 1))
        (fixture / "retirement-pressure-client.bin").write_bytes(struct.pack(
            "<40s64s9Q", COMMIT.encode(), (b"3" if funded else b"2") * 64, source, client, units,
            eof, 94, sequence, 1450, 0 if funded else 1450, 4096 if funded else 0))
        if units == 4:
            (fixture / "retirement-pressure-close-owner.bin").write_bytes(struct.pack(
                "<40s6Q", COMMIT.encode(), source, client, 101, 102, 105, 105))
            (fixture / "retirement-pressure-close-client.bin").write_bytes(struct.pack(
                "<40s4Q", COMMIT.encode(), source, client, 105, 105))

class Evidence(unittest.TestCase):
    def test_reaper_pressure_binds_existing_extent_and_exact_queue_recovery(self):
        with TemporaryDirectory() as parent:
            root = Path(parent).resolve()
            fixture = root / "flitzfs-reaper-pressure-51"
            fixture.mkdir()
            eof, shortfall = 36831232, 131072
            with (fixture / "dense-retirement.flfs").open("xb") as image:
                image.truncate(eof)
            owner = fixture / "reaper-pressure-owner.bin"
            client = fixture / "reaper-pressure-client.bin"
            owner.write_bytes(struct.pack("<40s11Q", COMMIT.encode(), 51, 43, eof, 3, 7, shortfall,
                                          shortfall * 7, 2, 1, 2, 87))
            client.write_bytes(struct.pack("<40s64s5Q", COMMIT.encode(), b"3" * 64, 51, 43, eof, 94, 87))
            result = read_reaper_pressure(root, COMMIT)
            self.assertEqual((result["queued_inodes"], result["reaped_batches"], result["recovered_sequence"]),
                             (3, 7, 87))
            with self.assertRaisesRegex(ValueError, "arrival receipts missing"):
                read_reaper_pressure(root, COMMIT, require_arrival=True)
            for path, at, value, reason in (
                (owner, 40 + 8 * 5, shortfall // 2, "capacity mismatch"),
                (owner, 40 + 8 * 3, 2, "work mismatch"),
                (client, 104 + 8 * 2, eof + 65536, "capacity mismatch"),
                (client, 104 + 8 * 4, 86, "checkpoint mismatch"),
            ):
                original = path.read_bytes()
                path.write_bytes(original[:at] + struct.pack("<Q", value) + original[at+8:])
                with self.subTest(path=path.name, at=at), self.assertRaisesRegex(ValueError, reason):
                    read_reaper_pressure(root, COMMIT)
                path.write_bytes(original)
            arrival_owner = fixture / "reaper-pressure-arrival-owner.bin"
            arrival_client = fixture / "reaper-pressure-arrival-client.bin"
            arrival_owner.write_bytes(struct.pack("<40s10Q", COMMIT.encode(), 51, 43, 10**7, 1000, 1110,
                                                  1120, 1190, 3, 0, 3))
            arrival_client.write_bytes(struct.pack("<40s5Q", COMMIT.encode(), 51, 43, 10**7, 1100, 1230))
            result = read_reaper_pressure(root, COMMIT, require_arrival=True)
            self.assertEqual(result["schema"], 2)
            self.assertEqual(result["foreground"]["remaining_batches_lower_bound"], 3)
            for path, field, value, reason in (
                (arrival_owner, 8, 1, "quote did not yield"),
                (arrival_owner, 4, 1090, "foreground interval"),
                (arrival_client, 2, 10**6, "foreground interval"),
                (arrival_client, 4, 1119, "foreground interval"),
            ):
                original = path.read_bytes()
                at = 40 + 8 * field
                path.write_bytes(original[:at] + struct.pack("<Q", value) + original[at+8:])
                with self.subTest(path=path.name, field=field), self.assertRaisesRegex(ValueError, reason):
                    read_reaper_pressure(root, COMMIT, require_arrival=True)
                path.write_bytes(original)

            arrival_client.write_bytes(arrival_client.read_bytes() + struct.pack("<2Q", 0, 4096))
            with self.assertRaisesRegex(ValueError, "arrival receipts missing"):
                read_reaper_pressure(root, COMMIT, require_repeat=True)
            repeat_owner = fixture / "reaper-pressure-repeat-owner.bin"
            repeat_client = fixture / "reaper-pressure-repeat-client.bin"
            repeat_owner.write_bytes(struct.pack("<40s10Q", COMMIT.encode(), 51, 43, 10**7, 1280, 1330,
                                                  1340, 1350, 3, 0, 3))
            repeat_client.write_bytes(struct.pack("<40s7Q", COMMIT.encode(), 51, 43, 10**7, 1320, 1400, 4096, 4096))
            result = read_reaper_pressure(root, COMMIT, require_repeat=True)
            self.assertEqual(result["schema"], 3)
            self.assertEqual((result["foreground"]["offset"], result["repeat_foreground"]["offset"]), (0, 4096))
            for path, field, value, reason in (
                (repeat_owner, 3, 1210, "repeated foreground interval"),
                (repeat_client, 5, 0, "repeated foreground range"),
                (repeat_client, 6, 3072, "repeated foreground range"),
            ):
                original = path.read_bytes()
                at = 40 + 8 * field
                path.write_bytes(original[:at] + struct.pack("<Q", value) + original[at+8:])
                with self.subTest(path=path.name, field=field), self.assertRaisesRegex(ValueError, reason):
                    read_reaper_pressure(root, COMMIT, require_repeat=True)
                path.write_bytes(original)

    def test_retirement_pressure_binds_the_refused_and_acknowledged_retries(self):
        with TemporaryDirectory() as parent:
            root = Path(parent).resolve()
            retirement_pressure_fixtures(root)
            arms = read_retirement_pressure(root, COMMIT)["arms"]
            self.assertEqual([arm["refusals"] for arm in arms], [2, 2, 1])
            self.assertEqual([arm["remaining_shortfall"] for arm in arms], [131072, 65536, 0])
            self.assertEqual([arm["acknowledged_bytes"] for arm in arms], [0, 0, 4096])
            self.assertEqual([arm["retirement_fences"] for arm in arms], [0, 2, 2])
            with self.assertRaisesRegex(ValueError, "four mounted pressure fixtures"):
                read_retirement_pressure(root, COMMIT, require_cleanup=True)

    def test_retirement_pressure_requires_exact_cleanup_at_the_original_ceiling(self):
        with TemporaryDirectory() as parent:
            root = Path(parent).resolve()
            retirement_pressure_fixtures(root, cleanup=True)
            result = read_retirement_pressure(root, COMMIT, require_cleanup=True)
            self.assertEqual(result["schema"], 2)
            self.assertEqual([arm["retired_bytes"] for arm in result["arms"]], [0, 65536, 131072, 262144])
            self.assertEqual(result["arms"][3]["cleanup"], dict(before_write=101, before_change=102,
                                                                 after_write=105, after_change=105))
            fixture = root / "flitzfs-retirement-pressure-55"
            changes = (
                ("close-owner", 40, 0, 54, "Cleanup actor"),
                ("close-owner", 40, 4, 101, "Cleanup changed"),
                ("close-client", 40, 3, 106, "Cleanup changed"),
                ("client", 104, 3, 2949120, "Cleanup changed"),
            )
            for kind, prefix, field, value, reason in changes:
                receipt = fixture / f"retirement-pressure-{kind}.bin"
                original = receipt.read_bytes()
                at = prefix + 8 * field
                receipt.write_bytes(original[:at] + struct.pack("<Q", value) + original[at+8:])
                image = fixture / "dense-retirement.flfs"
                if kind == "client":
                    with image.open("r+b") as stream:
                        stream.truncate(value)
                with self.subTest(kind=kind, field=field), self.assertRaisesRegex(ValueError, reason):
                    read_retirement_pressure(root, COMMIT, require_cleanup=True)
                receipt.write_bytes(original)
                if kind == "client":
                    with image.open("r+b") as stream:
                        stream.truncate(2883584)

    def test_retirement_pressure_refuses_mismatched_ceiling_retry_and_recovery(self):
        with TemporaryDirectory() as parent:
            root = Path(parent).resolve()
            retirement_pressure_fixtures(root)
            fixture = root / "flitzfs-retirement-pressure-52"
            cases = (
                ("owner", 40, 3, 2818048, "initial control"),
                ("owner", 40, 6, 1, "retirement capacity"),
                ("client", 104, 7, 0, "refusal and acknowledgement"),
                ("client", 104, 5, 25, "flush or recovery"),
                ("client", 104, 0, 53, "actor mismatch"),
            )
            for kind, prefix, field, value, reason in cases:
                receipt = fixture / f"retirement-pressure-{kind}.bin"
                original = receipt.read_bytes()
                at = prefix + 8 * field
                receipt.write_bytes(original[:at] + struct.pack("<Q", value) + original[at+8:])
                with self.subTest(kind=kind, field=field), self.assertRaisesRegex(ValueError, reason):
                    read_retirement_pressure(root, COMMIT)
                receipt.write_bytes(original)
            (root / "flitzfs-retirement-pressure-51").rename(root / "omitted-pinned-reader")
            with self.assertRaisesRegex(ValueError, "three mounted pressure fixtures"):
                read_retirement_pressure(root, COMMIT)

    def test_retirement_write_binds_the_write_to_both_provider_fences(self):
        with TemporaryDirectory() as parent:
            root = Path(parent).resolve()
            retirement_write_fixtures(root)
            result = read_retirement_write(root, COMMIT)
            self.assertTrue(result["complete"])
            arms = result["arms"]
            self.assertEqual([arm["retirement_fences"] for arm in arms], [0, 4, 2])
            self.assertEqual([arm["queued_through_fences_ns"] for arm in arms], [0, 43000, 43000])
            self.assertEqual([arm["explicit_flush_ns"] for arm in arms], [15000] * 3)
            self.assertEqual(sum(arm["acknowledged_bytes"] for arm in arms), 12288)

    def test_retirement_write_refuses_misordered_callbacks_and_acks(self):
        with TemporaryDirectory() as parent:
            root = Path(parent).resolve()
            retirement_write_fixtures(root)
            fixture = root / "flitzfs-retirement-write-52"
            cases = (
                ("owner", 40, 16, 2522, "queued through both retirement fences"),
                ("owner", 40, 18, 2554, "queued through both retirement fences"),
                ("owner", 40, 8, 0, "recovery or clock mismatch"),
                ("client", 104, 13, 2580, "explicitly flushed"),
                ("client", 104, 1, 53, "actor mismatch"),
            )
            for kind, prefix, field, value, reason in cases:
                receipt = fixture / f"retirement-write-{kind}.bin"
                original = receipt.read_bytes()
                at = prefix + 8 * field
                receipt.write_bytes(original[:at] + struct.pack("<Q", value) + original[at+8:])
                with self.subTest(kind=kind, field=field), self.assertRaisesRegex(ValueError, reason):
                    read_retirement_write(root, COMMIT)
                receipt.write_bytes(original)
            (root / "flitzfs-retirement-write-51").rename(root / "omitted-uncontended-write")
            with self.assertRaisesRegex(ValueError, "three mounted aligned write fixtures"):
                read_retirement_write(root, COMMIT)

    def test_retirement_mixed_checks_rotated_arms_and_write_burst_latency(self):
        with TemporaryDirectory() as parent:
            root = Path(parent).resolve()
            retirement_load_fixtures(root, mixed=True)
            result = read_retirement_mixed(root, COMMIT)
            self.assertTrue(result["complete"])
            arms = result["arms"]
            self.assertEqual([arm["units_per_batch"] for arm in arms], [0, 1, 2, 1, 2, 0, 2, 0, 1])
            self.assertEqual(sum(arm["requests"] for arm in arms), 1152)
            for arm in arms:
                self.assertEqual(arm["write_burst_scheduled_to_completion_ns"], 150000)
                self.assertEqual(arm["scheduled_to_completion"]["max_ns"], 193000)
                self.assertEqual([write["flush_ns"] for write in arm["writes"]], [15000, 45000])
                self.assertEqual(arm["recovered_sequence"], 79)
                self.assertEqual(arm["image_bytes"] - arm["image_bytes_before_writes"],
                                 65536 * (2 - arm["units_per_batch"]))

    def test_retirement_mixed_refuses_unmatched_epochs_and_write_order(self):
        with TemporaryDirectory() as parent:
            root = Path(parent).resolve()
            retirement_load_fixtures(root, mixed=True)
            fixture = root / "flitzfs-retirement-mixed-52"
            receipt = fixture / "retirement-mixed-client.bin"
            original = receipt.read_bytes()
            for field, value, reason in ((1, 1, "load order"), (3, 0, "fresh writable recovery"),
                                         (6, 331002, "scheduled or acknowledged phase"),
                                         (14, 595180, "resumed before")):
                receipt.write_bytes(original[:field*8] + struct.pack("<Q", value) + original[(field+1)*8:])
                with self.subTest(field=field), self.assertRaisesRegex(ValueError, reason):
                    read_retirement_mixed(root, COMMIT)
                receipt.write_bytes(original)
            (root / "flitzfs-retirement-mixed-51").rename(root / "omitted-mixed-baseline")
            with self.assertRaisesRegex(ValueError, "three mounted mixed load arms per epoch"):
                read_retirement_mixed(root, COMMIT)

    def test_retirement_load_preserves_scheduled_lateness_and_overlap(self):
        with TemporaryDirectory() as parent:
            root = Path(parent).resolve()
            retirement_load_fixtures(root)
            result = read_retirement_load(root, COMMIT)
            self.assertTrue(result["complete"])
            arms = result["arms"]
            self.assertEqual([arm["requests"] for arm in arms], [128, 128, 128])
            self.assertEqual([arm["overlapping_reads"] for arm in arms], [0, 2, 1])
            self.assertEqual([arm["fences"] for arm in arms], [0, 4, 2])
            self.assertEqual(arms[2]["flush_total_ns"], 14000)
            for arm in arms:
                self.assertEqual(arm["issue_lateness"], dict(p50_ns=7000, p95_ns=7000, p99_ns=7000, max_ns=101000))
                self.assertEqual(arm["read_file"]["max_ns"], 20000)
                self.assertEqual(arm["scheduled_to_completion"]["max_ns"], 121000)

    def test_retirement_load_refuses_schedule_fence_and_receipt_mismatch(self):
        with TemporaryDirectory() as parent:
            root = Path(parent).resolve()
            retirement_load_fixtures(root)
            fixture = root / "flitzfs-retirement-load-52"
            for name, position, replacement in (("schedule", 0, 1), ("owner", 40 + 14 * 8, 1),
                                                 ("client", 104 + 7 * 8, 4096)):
                path = fixture / f"retirement-load-{name}.bin"
                original = path.read_bytes()
                path.write_bytes(original[:position] + struct.pack("<Q", replacement) + original[position+8:])
                with self.subTest(receipt=name), self.assertRaises(ValueError):
                    read_retirement_load(root, COMMIT)
                path.write_bytes(original)
            path = fixture / "retirement-load-client.bin"
            path.write_bytes(path.read_bytes()[:-1])
            with self.assertRaisesRegex(ValueError, "receipt size"):
                read_retirement_load(root, COMMIT)

    def test_retirement_load_requires_the_matched_baseline(self):
        with TemporaryDirectory() as parent:
            root = Path(parent).resolve()
            retirement_load_fixtures(root)
            (root / "flitzfs-retirement-load-51").rename(root / "omitted-baseline")
            with self.assertRaisesRegex(ValueError, "three mounted load fixtures"):
                read_retirement_load(root, COMMIT)

    def test_retirement_pair_requires_both_exact_arms(self):
        reports = retirement_reports()
        accepted = validate_retirement_pair(reports[::-1], COMMIT)
        self.assertTrue(accepted["complete"])
        self.assertEqual(accepted["arms"], reports)
        with self.assertRaises(ValueError):
            validate_retirement_pair(reports[:1], COMMIT)
        for key, value in (("commit", "b" * 40), ("source_process", 51), ("client_process", 54),
                           ("units_per_batch", 1), ("fences", 4), ("retired_bytes", 65536),
                           ("image_bytes", 2752513), ("turns", []), ("admission", "live"),
                           ("cpu_verified", False), ("source_retired", 1), ("payload_digest", "3" * 64),
                           ("payload_digest", "0" * 64)):
            wrong = deepcopy(reports)
            wrong[1][key] = value
            with self.subTest(field=key), self.assertRaises(ValueError):
                validate_retirement_pair(wrong, COMMIT)
        wrong = deepcopy(reports)
        wrong[0]["client_process"] = wrong[1]["client_process"] = 52
        with self.assertRaisesRegex(ValueError, "actor mismatch"):
            validate_retirement_pair(wrong, COMMIT)

    def test_retirement_timings_are_paired_by_turn(self):
        for key, value in (("client_read_ns", 349), ("owner_turn_ns", 469),
                           ("first_flush_ns", 351), ("second_flush_ns", 0), ("wait_lower_bound_ns", True)):
            reports = retirement_reports()
            reports[0]["turns"][0][key] = value
            with self.subTest(field=key), self.assertRaises(ValueError):
                validate_retirement_pair(reports, COMMIT)

    def test_retirement_artifacts_match_the_raw_source_receipts(self):
        with TemporaryDirectory() as parent:
            root = Path(parent).resolve()
            reports = retirement_reports()
            for report in reports:
                fixture = root / f"flitzfs-retirement-probe-{report['source_process']}"
                fixture.mkdir()
                (fixture / "dense-retirement.json").write_text(json.dumps(report), encoding="utf-8")
                with (fixture / "dense-retirement.flfs").open("wb") as image:
                    image.truncate(report["image_bytes"])
                header = (report["units_per_batch"], report["retired_bytes"], report["fences"], report["image_bytes"])
                timing = tuple(turn[key] for turn in report["turns"] for key in
                               ("first_flush_ns", "second_flush_ns", "owner_turn_ns", "wait_lower_bound_ns"))
                (fixture / "dense-retirement.bin").write_bytes(struct.pack("<12Q", *header, *timing, *([0] * (8 - len(timing)))))
            self.assertTrue(read_retirement_pair(root, COMMIT)["complete"])
            binary = fixture / "dense-retirement.bin"
            original = binary.read_bytes()
            binary.write_bytes(original + b"\x00")
            with self.assertRaisesRegex(ValueError, "receipt size"):
                read_retirement_pair(root, COMMIT)
            binary.write_bytes(original[:-1] + b"\x01")
            with self.assertRaisesRegex(ValueError, "source receipt"):
                read_retirement_pair(root, COMMIT)
            binary.write_bytes(original)
            (fixture / "mount").mkdir()
            with self.assertRaisesRegex(ValueError, "mount cleanup"):
                read_retirement_pair(root, COMMIT)

    def test_complete_profiles(self):
        for profile in ("basic", "mutations", "delete", "crash"):
            with self.subTest(profile=profile):
                self.assertTrue(validate_pair(*reports(profile), profile, COMMIT)["complete"])

    def test_external_crash_actor_binding(self):
        # Historical schema-2 observations remain readable, but cannot be used
        # as evidence for the new live external-client campaign.
        legacy = reports("crash")
        self.assertTrue(validate_pair(*legacy, "crash", COMMIT)["complete"])
        with self.assertRaises(ValueError):
            validate_pair(*legacy, "crash", COMMIT, require_external=True)
        pair = reports("crash")
        for position, item in enumerate(pair):
            item.update(source_protocol="external-client", client_process=23,
                        host_self_io_rejected=position == 0,
                        client_flush_callback_observed=position == 0)
        self.assertTrue(validate_pair(*pair, "crash", COMMIT, require_external=True)["complete"])
        for position in (0, 1):
            for key in ("source_protocol", "client_process", "host_self_io_rejected",
                        "client_flush_callback_observed"):
                invalid = deepcopy(pair)
                del invalid[position][key]
                with self.subTest(position=position, missing=key), self.assertRaises(ValueError):
                    validate_pair(*invalid, "crash", COMMIT, require_external=True)
            for key, value in (("client_process", True), ("client_process", 0),
                               ("client_process", 17), ("client_process", 18),
                               ("client_process", 29), ("source_protocol", "self-client"),
                               ("host_self_io_rejected", position != 0),
                               ("host_self_io_rejected", int(position == 0)),
                               ("client_flush_callback_observed", position != 0)):
                invalid = deepcopy(pair)
                invalid[position][key] = value
                with self.subTest(position=position, key=key, value=value), self.assertRaises(ValueError):
                    validate_pair(*invalid, "crash", COMMIT, require_external=True)
        wrong = reports("mutations")
        for item in wrong:
            item["profile"] = "foreign"
        for position, item in enumerate(wrong):
            item.update(source_protocol="external-client", client_process=23,
                        host_self_io_rejected=position == 0,
                        client_flush_callback_observed=position == 0)
        with self.assertRaises(ValueError):
            validate_pair(*wrong, "mutations", COMMIT)

    def test_ordered_external_clients(self):
        for profile in ("basic", "mutations", "delete"):
            legacy = reports(profile)
            self.assertTrue(validate_pair(*legacy, profile, COMMIT)["complete"])
            with self.assertRaises(ValueError):
                validate_pair(*legacy, profile, COMMIT, require_external=True)
            pair = reports(profile)
            for position, item in enumerate(pair):
                item.update(source_protocol="external-client", client_process=23,
                            host_self_io_rejected=position == 0,
                            client_flush_callback_observed=position == 0)
            with self.subTest(profile=profile):
                self.assertTrue(validate_pair(*pair, profile, COMMIT, require_external=True)["complete"])
            for position in (0, 1):
                for key in ("source_protocol", "client_process", "host_self_io_rejected",
                            "client_flush_callback_observed"):
                    invalid = deepcopy(pair)
                    del invalid[position][key]
                    with self.subTest(profile=profile, position=position, missing=key), self.assertRaises(ValueError):
                        validate_pair(*invalid, profile, COMMIT, require_external=True)
                for key, value in (("client_process", True), ("client_process", 0),
                                   ("client_process", 17), ("client_process", 18),
                                   ("client_process", 29), ("source_protocol", "self-client"),
                                   ("host_self_io_rejected", position != 0),
                                   ("host_self_io_rejected", int(position == 0)),
                                   ("client_flush_callback_observed", position != 0)):
                    invalid = deepcopy(pair)
                    invalid[position][key] = value
                    with self.subTest(profile=profile, position=position, key=key, value=value), self.assertRaises(ValueError):
                        validate_pair(*invalid, profile, COMMIT, require_external=True)

    def test_ram_external_actor_and_completion(self):
        legacy = dict(schema=1, phase="ram-handoff", commit=COMMIT, epoch=2,
                      user_bytes=65609, locked_peak=16 * 1024**2 + 512 * 1024,
                      locked_after=0, contexts=0, cpu_verified=True, mounted=True,
                      unmounted=True, recovered_capacity_failure=True, gpu=False,
                      complete=True, stale_candidate_rejected=True, repeat_suppressed=True,
                      source_process=17, volume_serial=0x58005257, raw_payload=65536,
                      compressed_payload=1000, generation=21, idle_copy_steps=4)
        self.assertEqual(validate_ram_report(legacy, COMMIT), legacy)
        with self.assertRaises(ValueError):
            validate_ram_report(legacy, COMMIT, require_external=True)
        current = dict(legacy, source_protocol="external-client", client_process=23,
                       host_self_io_rejected=True, client_flush_callback_observed=True)
        self.assertEqual(validate_ram_report(current, COMMIT, require_external=True), current)
        for key in tuple(current):
            bad = deepcopy(current)
            del bad[key]
            with self.subTest(missing=key), self.assertRaises(ValueError):
                validate_ram_report(bad, COMMIT, require_external=True)
        for key, value in (("client_process", 17), ("client_process", 0), ("client_process", True),
                           ("source_protocol", "self-client"), ("host_self_io_rejected", False),
                           ("client_flush_callback_observed", False), ("complete", False),
                           ("locked_after", 1), ("contexts", 1), ("idle_copy_steps", 0),
                           ("idle_copy_steps", 257), ("compressed_payload", 65536),
                           ("gpu", True), ("unknown", 1)):
            bad = dict(current)
            bad[key] = value
            with self.subTest(key=key, value=value), self.assertRaises(ValueError):
                validate_ram_report(bad, COMMIT, require_external=True)

    def test_missing_extra_and_mismatched_fields(self):
        for profile in ("basic", "mutations", "delete", "crash"):
            original = reports(profile)
            for position in (0, 1):
                for key in original[position]:
                    pair = deepcopy(original);del pair[position][key]
                    with self.subTest(profile=profile, position=position, missing=key):
                        with self.assertRaises(ValueError):validate_pair(*pair, profile, COMMIT)
                pair = deepcopy(original);pair[position]["unknown"] = 1
                with self.assertRaises(ValueError):validate_pair(*pair, profile, COMMIT)
            for key in ("commit", "source_process", "user_bytes", "inode", "namespace_sequence",
                        "generation", "image_bytes", "image_cap", "contexts", "cpu_verified",
                        "dispatcher_stopped", "explicit_flush_observed", "gpu"):
                pair = deepcopy(original)
                value = pair[1][key]
                pair[1][key] = not value if type(value) is bool else "b" * 40 if key == "commit" else value + 1
                with self.subTest(profile=profile, changed=key):
                    with self.assertRaises(ValueError):validate_pair(*pair, profile, COMMIT)

    def test_acknowledged_metadata_and_data_cannot_change(self):
        for profile in ("mutations", "delete", "crash"):
            for key in ("creation_time", "last_access_time", "last_write_time", "change_time",
                        "attributes", "reservation", "data_digest", "security_digest", "keep_digest", "file_count"):
                pair = reports(profile);value = pair[1][key]
                pair[1][key] = "4" * 64 if isinstance(value, str) else value + 4096 if key == "reservation" else value + 1
                with self.subTest(profile=profile, changed=key):
                    with self.assertRaises(ValueError):validate_pair(*pair, profile, COMMIT)

    def test_type_confusion_and_budget(self):
        for profile in ("basic", "mutations", "delete", "crash"):
            for key in ("schema", "source_process", "observer_process", "user_bytes", "inode",
                        "namespace_sequence", "generation", "image_bytes", "image_cap", "contexts"):
                pair = reports(profile);pair[1][key] = True
                with self.subTest(profile=profile, key=key):
                    with self.assertRaises(ValueError):validate_pair(*pair, profile, COMMIT)
            for key in ("cpu_verified", "gpu", "explicit_flush_observed", "dispatcher_stopped"):
                pair = reports(profile);pair[1][key] = int(pair[1][key])
                with self.assertRaises(ValueError):validate_pair(*pair, profile, COMMIT)
            pair = reports(profile);pair[0]["image_bytes"] = 4194305
            with self.assertRaises(ValueError):validate_pair(*pair, profile, COMMIT)
            pair = reports(profile);pair[0]["observer_process"] = 99
            with self.assertRaises(ValueError):validate_pair(*pair, profile, COMMIT)

    def test_restart_continuation(self):
        for profile in ("restart", "crash-restart"):
            a, b = reports("crash" if profile == "crash-restart" else "mutations")
            a.update(profile=profile, phase="ack" if profile == "crash-restart" else "state",
                     user_bytes=7001, inode=2, file_count=1, keep_digest="0" * 64,
                     contexts=1 if profile == "crash-restart" else 0,
                     dispatcher_stopped=profile == "restart")
            b = deepcopy(a)
            b.update(phase="verify", observer_process=18, contexts=0, explicit_flush_observed=False,
                     dispatcher_stopped=False, file_count=2, keep_digest="3" * 64,
                     namespace_sequence=a["namespace_sequence"]+5, generation=a["generation"]+10,
                     image_bytes=a["image_bytes"]+65536, last_access_time=a["last_access_time"]+1,
                     state_digest="4"*64, source_ack_digest="5"*64, resumer_process=19)
            continued = dict(schema=1, profile=profile, phase="continued", commit=COMMIT,
                             source_process=17, observer_process=19, source_ack_digest="5"*64,
                             continued_state_digest="4"*64, generation=b["generation"],
                             namespace_sequence=b["namespace_sequence"], image_bytes=b["image_bytes"])
            result = validate_continuation(a, continued, b, profile, COMMIT)
            self.assertTrue(result["complete"])
            if profile in ("restart", "crash-restart"):
                external_source, external_final = deepcopy(a), deepcopy(b)
                for position, item in enumerate((external_source, external_final)):
                    item.update(source_protocol="external-client", client_process=23,
                                host_self_io_rejected=position == 0,
                                client_flush_callback_observed=position == 0)
                self.assertTrue(validate_continuation(external_source, continued, external_final,
                    profile, COMMIT, require_external=True)["complete"])
                with self.assertRaises(ValueError):
                    validate_continuation(a, continued, b, profile, COMMIT, require_external=True)
                for alias in (17, 18, 19):
                    bad_source, bad_final = deepcopy(external_source), deepcopy(external_final)
                    bad_source["client_process"] = bad_final["client_process"] = alias
                    with self.subTest(client_alias=alias), self.assertRaises(ValueError):
                        validate_continuation(bad_source, continued, bad_final,
                                              profile, COMMIT, require_external=True)

            for key in ("image_bytes", "generation", "namespace_sequence"):
                self.assertEqual(result[key], b[key], "hosted budget must use the final continued state")
            for key in continued:
                bad = deepcopy(continued)
                value = bad[key]
                bad[key] = ("6"*64 if "digest" in key else "wrong") if isinstance(value, str) else value+1
                with self.subTest(profile=profile, changed=key):
                    with self.assertRaises(ValueError):validate_continuation(a, bad, b, profile, COMMIT)
                missing = deepcopy(continued);del missing[key]
                with self.assertRaises(ValueError):validate_continuation(a, missing, b, profile, COMMIT)
            for key in ("user_bytes", "creation_time", "attributes", "reservation", "data_digest",
                        "security_digest", "last_write_time", "change_time", "state_digest", "source_ack_digest"):
                bad = deepcopy(b);value = bad[key]
                bad[key] = "6"*64 if isinstance(value, str) else value+4096 if key=="reservation" else value+1
                with self.subTest(profile=profile, final=key):
                    with self.assertRaises(ValueError):validate_continuation(a, continued, bad, profile, COMMIT)
            bad = deepcopy(b);bad["generation"] = a["generation"]
            with self.assertRaises(ValueError):validate_continuation(a, continued, bad, profile, COMMIT)

    def test_wrong_profile_and_duplicate_json(self):
        for selected in ("basic", "mutations", "delete", "crash"):
            for actual in ("basic", "mutations", "delete", "crash"):
                if selected != actual:
                    with self.assertRaises(ValueError):validate_pair(*reports(actual), selected, COMMIT)
        with self.assertRaises(ValueError):
            json.loads('{"schema":1,"schema":2}', object_pairs_hook=unique_object)

    def test_report_readers_bound_growth_after_inspection(self):
        path = Path("in-memory-report.json")
        one = b'{"schema":1}\n'
        for read_report_file, raw, expected in (
                (read_report, one, {"schema": 1}),
                (read_restart_records, one * 2, [{"schema": 1}, {"schema": 1}])):
            for content in (raw, raw + b"growth"):
                with self.subTest(reader=read_report_file.__name__, size=len(content)):
                    with BytesIO(content) as stream, \
                         patch("verify_windows_write_probe.regular", return_value=SimpleNamespace(st_size=len(raw))), \
                         patch.object(Path, "open", return_value=stream), \
                         patch.object(stream, "read", wraps=stream.read) as read:
                        if content == raw:
                            self.assertEqual(read_report_file(path), expected)
                        else:
                            with self.assertRaisesRegex(ValueError, "report changed"):
                                read_report_file(path)
                        read.assert_called_once_with(len(raw) + 1)

if __name__ == "__main__":
    unittest.main()
