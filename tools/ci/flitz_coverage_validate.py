"""Validate one fresh native line/branch coverage profile before any upload.

The caller must independently obtain the complete maintained source inventory,
effective compile closure, exact executed test roster, and fresh empty/measured
reports from the same binaries.  This tool checks that evidence, not its origin.
It never runs a compiler, discovers reports, changes a test result, or uploads.
"""

from __future__ import annotations

import argparse
import hashlib
import json
import os
import re
import stat
import sys
from dataclasses import dataclass, field
from pathlib import Path

SCHEMA = "flitz-native-coverage-scope-v1"
RECEIPT_SCHEMA = "flitz-native-coverage-receipt-v2"
PRODUCER_SCHEMA = "flitz-native-coverage-producer-v1"
SUMMARY_KEYS = ("LF", "LH", "BRF", "BRH")
REPORT_CAP = 64 * 1024 * 1024
SCOPE_CAP = 16 * 1024 * 1024
SOURCE_CAP = 128 * 1024 * 1024
OBJECT_CAP = 2 * 1024 * 1024 * 1024
ROLE_CAP = 32768
ROW_CAP = 2_000_000
U64 = (1 << 64) - 1
HEX64 = re.compile(r"[0-9a-f]{64}\Z")
HEX_HEAD = re.compile(r"(?:[0-9a-f]{40}|[0-9a-f]{64})\Z")
PART = re.compile(r"[A-Za-z0-9_.+@-]{1,255}\Z")
LABEL = re.compile(r"[A-Za-z0-9_.+@-]{1,128}\Z")
NUMBER = re.compile(r"(?:0|[1-9][0-9]{0,19})\Z")
RESERVED = {"CON", "PRN", "AUX", "NUL", "CLOCK$"} | {f"{base}{n}" for base in ("COM", "LPT") for n in range(1, 10)}


class Refusal(ValueError):
    """Fixed safe reason only; do not emit source lines or input values."""


def require(condition, reason):
    if not condition:
        raise Refusal(reason)


def digest(data):
    return hashlib.sha256(data).hexdigest()


def canonical(value):
    return (json.dumps(value, sort_keys=True, separators=(",", ":"), ensure_ascii=True, allow_nan=False) + "\n").encode(
        "ascii"
    )


def unique_object(items):
    result = {}
    for key, value in items:
        require(key not in result, "duplicate-json-key")
        result[key] = value
    return result


def reject_constant(_):
    raise Refusal("json-constant")


def keys(obj, expected):
    require(isinstance(obj, dict) and set(obj) == set(expected), "schema-keys")


def uint(value, cap=U64):
    require(type(value) is int and 0 <= value <= cap, "integer-range")
    return value


def number(value, cap=U64):
    require(NUMBER.fullmatch(value) is not None, "integer-spelling")
    return uint(int(value), cap)


def label(value):
    require(isinstance(value, str) and LABEL.fullmatch(value) is not None, "label")
    return value


def sha(value):
    require(isinstance(value, str) and HEX64.fullmatch(value) is not None, "sha256")
    return value


def relative_name(value):
    require(isinstance(value, str) and 0 < len(value) <= 1024, "path")
    parts = value.split("/")
    require(
        all(
            PART.fullmatch(p)
            and p not in (".", "..")
            and not p.endswith(".")
            and p.split(".")[0].upper() not in RESERVED
            for p in parts
        ),
        "path",
    )
    return value


def safe_text(value, cap):
    require(isinstance(value, str) and 0 < len(value) <= cap and all(c.isprintable() for c in value), "text")
    return value


def sorted_unique(values, check):
    require(isinstance(values, list) and len(values) <= ROLE_CAP, "list")
    result = [check(value) for value in values]
    require(result == sorted(set(result)), "list-order-or-duplicate")
    return result


def sorted_paths(values):
    result = sorted_unique(values, relative_name)
    require(len({p.casefold() for p in result}) == len(result), "path-alias")
    return result


def parse_scope(raw):
    require(len(raw) <= SCOPE_CAP, "scope-cap")
    try:
        scope = json.loads(raw.decode("ascii"), object_pairs_hook=unique_object, parse_constant=reject_constant)
    except (UnicodeError, json.JSONDecodeError, RecursionError) as exc:
        raise Refusal("scope-json") from exc
    keys(
        scope,
        (
            "schema",
            "repo",
            "head",
            "lane",
            "run",
            "compiler",
            "source_files",
            "compiled_sources",
            "uncompiled_sources",
            "objects",
            "profile_inputs",
            "registered_tests",
            "passed_tests",
            "skipped_tests",
        ),
    )
    require(scope["schema"] == SCHEMA, "schema")
    require(scope["repo"] in ("FlitzZip", "FlitzFS", "FlitzRAM"), "repo")
    require(isinstance(scope["head"], str) and HEX_HEAD.fullmatch(scope["head"]), "head")
    require(len(scope["head"]) == 40, "head-native-width")
    label(scope["lane"])
    run = scope["run"]
    keys(run, ("id", "attempt", "job"))
    label(run["id"])
    require(uint(run["attempt"], (1 << 31) - 1) > 0, "run-attempt")
    label(run["job"])
    compiler = scope["compiler"]
    keys(compiler, ("id", "version", "flags_sha256", "toolchain_sha256"))
    require(compiler["id"] in ("clang", "clang-cl", "gcc"), "compiler-id")
    safe_text(compiler["version"], 128)
    sha(compiler["flags_sha256"])
    sha(compiler["toolchain_sha256"])
    sources = scope["source_files"]
    objects = scope["objects"]
    profiles = scope["profile_inputs"]
    require(isinstance(profiles, list) and 0 < len(profiles) <= ROLE_CAP, "profile-inputs")
    if compiler["id"] in ("clang", "clang-cl"):
        require(len(profiles) == 1, "llvm-profile-count")
    require(isinstance(sources, list) and 0 < len(sources) <= ROLE_CAP, "sources")
    require(isinstance(objects, list) and 0 < len(objects) <= ROLE_CAP, "objects")
    for row in sources:
        keys(row, ("path", "sha256", "bytes", "lines", "class"))
        relative_name(row["path"])
        sha(row["sha256"])
        uint(row["bytes"], SOURCE_CAP)
        uint(row["lines"], ROW_CAP)
        require(row["class"] == "maintained", "source-class")
    for row in objects + profiles:
        keys(row, ("path", "sha256", "bytes"))
        relative_name(row["path"])
        sha(row["sha256"])
        require(uint(row["bytes"], OBJECT_CAP) > 0, "empty-object")
    all_sources = sorted_paths([r["path"] for r in sources])
    object_paths = sorted_paths([r["path"] for r in objects])
    profile_paths = sorted_paths([r["path"] for r in profiles])
    require(not ({p.casefold() for p in object_paths} & {p.casefold() for p in profile_paths}), "profile-object-alias")
    require(sum(r["bytes"] for r in sources) <= SOURCE_CAP, "source-cap")
    require(sum(r["bytes"] for r in objects + profiles) <= OBJECT_CAP, "object-profile-cap")
    compiled = sorted_paths(scope["compiled_sources"])
    uncompiled = sorted_paths(scope["uncompiled_sources"])
    require(
        bool(compiled)
        and not (set(compiled) & set(uncompiled))
        and set(compiled) | set(uncompiled) == set(all_sources),
        "source-partition",
    )
    registered = sorted_unique(scope["registered_tests"], lambda x: safe_text(x, 512))
    passed = sorted_unique(scope["passed_tests"], lambda x: safe_text(x, 512))
    skipped = sorted_unique(scope["skipped_tests"], lambda x: safe_text(x, 512))
    require(
        bool(passed) and not (set(passed) & set(skipped)) and set(passed) | set(skipped) == set(registered),
        "test-partition",
    )
    require(raw == canonical(scope), "scope-canonical")
    return scope


def is_link(info):
    return stat.S_ISLNK(info.st_mode) or bool(
        getattr(info, "st_file_attributes", 0) & getattr(stat, "FILE_ATTRIBUTE_REPARSE_POINT", 0)
    )


def mark(info):
    # Access time is not identity.  On Windows these are observational joins,
    # not an atomic namespace snapshot; the runner uses fresh isolated roots.
    return (info.st_dev, info.st_ino, info.st_mode, info.st_nlink, info.st_size, info.st_mtime_ns, info.st_ctime_ns)


def directory(path):
    path = Path(path).absolute()
    require(path.is_absolute() and path == path.resolve(strict=True), "directory-path")
    for segment in (*reversed(path.parents), path):
        info = segment.lstat()
        require(stat.S_ISDIR(info.st_mode) and not is_link(info), "directory-type")
    return path


def regular(path):
    path = Path(path).absolute()
    directory(path.parent)
    info = path.lstat()
    require(stat.S_ISREG(info.st_mode) and not is_link(info), "file-type")
    return path, info


def regular_read(path, cap, retain=False):
    path, initial = regular(path)
    require(0 <= initial.st_size <= cap, "file-cap")
    flags = os.O_RDONLY | getattr(os, "O_BINARY", 0) | getattr(os, "O_NOFOLLOW", 0) | getattr(os, "O_NONBLOCK", 0)
    fd = os.open(path, flags)
    try:
        require(mark(initial) == mark(os.fstat(fd)), "file-open-identity")
        h = hashlib.sha256()
        remaining = initial.st_size
        count_lines = 0
        last = b""
        data = bytearray() if retain else None
        while remaining:
            part = os.read(fd, min(65536, remaining))
            require(bool(part), "file-short")
            remaining -= len(part)
            h.update(part)
            count_lines += part.count(b"\n")
            last = part[-1:]
            if data is not None:
                data.extend(part)
        require(os.read(fd, 1) == b"", "file-extra")
        _, final = regular(path)
        require(mark(initial) == mark(os.fstat(fd)) == mark(final), "file-change")
    finally:
        os.close(fd)
    lines = count_lines + int(bool(last) and last != b"\n")
    return initial.st_size, h.hexdigest(), lines, bytes(data) if data is not None else None


def verify_roles(scope, source_root, build_root):
    source_root = directory(source_root)
    build_root = directory(build_root)
    require(
        source_root != build_root and source_root not in build_root.parents and build_root not in source_root.parents,
        "root-overlap",
    )
    for rows, base, is_source in (
        (scope["source_files"], source_root, True),
        (scope["objects"] + scope["profile_inputs"], build_root, False),
    ):
        for row in rows:
            n, observed, lines, _ = regular_read(base / row["path"], row["bytes"])
            require(n == row["bytes"] and observed == row["sha256"], "role-content")
            if is_source:
                require(lines == row["lines"], "source-line-extent")


@dataclass
class Record:
    lines: dict = field(default_factory=dict)
    branches: dict = field(default_factory=dict)
    functions: dict = field(default_factory=dict)
    calls: dict = field(default_factory=dict)
    summaries: dict = field(default_factory=dict)
    raw_records: list = field(default_factory=list)

    def geometry(self):
        return (set(self.lines), set(self.branches), self.functions, self.summaries.get("FNF"))


def put_unique(dest, key, value):
    require(key not in dest, "duplicate-record-key")
    dest[key] = value


def parts(text, count):
    values = text.split(",")
    require(len(values) == count, "record-fields")
    return values


def line_number(text, line_extent):
    value = number(text, line_extent)
    require(value > 0, "line-zero")
    return value


def function_parts(text):
    values = text.split(",", 1)
    require(len(values) == 2, "function-fields")
    safe_text(values[1], 8192)
    return values


def hit(count):
    return count is not None and count > 0


def detail_counts(rec):
    return {
        "LF": len(rec.lines),
        "LH": sum(map(hit, rec.lines.values())),
        "BRF": len(rec.branches),
        "BRH": sum(map(hit, rec.branches.values())),
    }


def native_denominator(rec):
    return tuple(rec.raw_records[0]["native"][key] for key in ("LF", "BRF"))


def finish_record(rec, compiler, empty):
    required = {"LF", "LH", "BRF", "BRH"}
    functions_present = bool(rec.functions or rec.calls or "FNF" in rec.summaries or "FNH" in rec.summaries)
    if functions_present:
        required.update(("FNF", "FNH"))
        require(rec.functions.keys() == rec.calls.keys(), "function-keyset")
        # LLVM summary counts logical functions while rows may enumerate
        # instantiations. Keep both; never substitute one for the other.
        require(rec.summaries.get("FNH", U64) <= rec.summaries.get("FNF", 0), "function-summary")
        require(rec.summaries.get("FNH", U64) <= sum(map(hit, rec.calls.values())), "function-hit-summary")
    require(set(rec.summaries) == required, "summary-fields")
    native = {key: rec.summaries[key] for key in SUMMARY_KEYS}
    detail = detail_counts(rec)
    require(native["LH"] <= native["LF"] and native["BRH"] <= native["BRF"], "native-summary-range")
    # LLVM native summaries count instantiations and individual unfolded branch
    # sides; LCOV detail has unique source lines and both sides of retained pairs.
    # Do not infer the missing branch identity. GCC normalized reports stay strict.
    if compiler == "gcc":
        require(native == detail, "summary-mismatch")
    if compiler in ("clang", "clang-cl"):
        pairs = {}
        for (line, pair, branch), count in rec.branches.items():
            pairs.setdefault(line, {}).setdefault(pair, {})[branch] = count
        for groups in pairs.values():
            require(set(groups) == set(range(len(groups))), "llvm-pair-order")
            for i, group in groups.items():
                require(set(group) == {2 * i, 2 * i + 1}, "llvm-pair-shape")
                a, b = group[2 * i], group[2 * i + 1]
                require(
                    (a is None and b is None) or (a is not None and b is not None and (a > 0 or b > 0)),
                    "llvm-pair-state",
                )
    if empty:
        require(
            not any(map(hit, rec.lines.values()))
            and not any(map(hit, rec.branches.values()))
            and not any(map(hit, rec.calls.values()))
            and rec.summaries.get("FNH", 0) == 0
            and native["LH"] == native["BRH"] == 0,
            "nonzero-baseline",
        )
    rec.raw_records.append({"native": native, "detail": detail})


def merge_record(old, new):
    # Duplicate records are admitted only for the same compiler profile and
    # identical geometry. Distinct branch sites cannot be identified across
    # separate exports merely by their local numeric ids.
    require(old.geometry() == new.geometry(), "duplicate-geometry")
    require(native_denominator(old) == native_denominator(new), "duplicate-native-denominator")
    old.raw_records.extend(new.raw_records)
    for key, count in new.lines.items():
        old.lines[key] = max(old.lines[key], count)
    for key, count in new.branches.items():
        previous = old.branches[key]
        if count is not None:
            old.branches[key] = count if previous is None else max(previous, count)
    for key, count in new.calls.items():
        old.calls[key] = max(old.calls[key], count)


def parse_lcov(raw, scope, empty):
    require(0 < len(raw) <= REPORT_CAP and raw.endswith(b"\n"), "report-extent")
    require(raw.count(b"\n") <= ROW_CAP and b"\r" not in raw and b"\x00" not in raw, "report-shape")
    try:
        text = raw.decode("utf-8", errors="strict")
    except UnicodeError as exc:
        raise Refusal("report-utf8") from exc
    source_rows = {r["path"]: r for r in scope["source_files"]}
    compiled = set(scope["compiled_sources"])
    reports = {}
    rec = None
    path = None
    records = 0
    for row in text[:-1].split("\n"):
        require(0 < len(row) <= 16384 and all(c.isprintable() for c in row), "report-row")
        if row == "TN:" and rec is None:
            continue
        if row.startswith("SF:"):
            require(rec is None, "nested-record")
            path = relative_name(row[3:])
            require(path in compiled, "unapproved-source")
            rec = Record()
            continue
        require(rec is not None, "row-outside-record")
        if row == "end_of_record":
            finish_record(rec, scope["compiler"]["id"], empty)
            if path in reports:
                merge_record(reports[path], rec)
            else:
                reports[path] = rec
            records += 1
            rec = path = None
            continue
        tag, sep, payload = row.partition(":")
        require(bool(sep), "report-tag")
        extent = source_rows[path]["lines"]
        if tag == "DA":
            a, b = parts(payload, 2)
            put_unique(rec.lines, line_number(a, extent), number(b))
        elif tag == "BRDA":
            a, b, c, d = parts(payload, 4)
            key = (line_number(a, extent), number(b, (1 << 32) - 1), number(c, (1 << 32) - 1))
            put_unique(rec.branches, key, None if d == "-" else number(d))
        elif tag == "FN":
            a, name = function_parts(payload)
            put_unique(rec.functions, name, line_number(a, extent))
        elif tag == "FNDA":
            a, name = function_parts(payload)
            put_unique(rec.calls, name, number(a))
        elif tag in ("LF", "LH", "BRF", "BRH", "FNF", "FNH"):
            put_unique(rec.summaries, tag, number(payload, ROW_CAP))
        else:
            raise Refusal("unknown-report-tag")
    require(rec is None and bool(reports), "unclosed-or-empty-report")
    return reports, records


def verify_producer(scope, raw, empty_raw, measured_raw):
    require(0 < len(raw) <= SCOPE_CAP, "producer-cap")
    try:
        producer = json.loads(raw.decode("ascii"), object_pairs_hook=unique_object, parse_constant=reject_constant)
    except (UnicodeError, json.JSONDecodeError, RecursionError) as exc:
        raise Refusal("producer-json") from exc
    keys(
        producer,
        (
            "schema",
            "state",
            "repo",
            "head",
            "lane",
            "config_sha256",
            "tools",
            "profile_count",
            "profile_bytes",
            "profdata",
            "scope_sha256",
            "empty",
            "observed",
            "tests",
            "actual_mount",
            "physical_gpu",
            "upload",
        ),
    )
    require(raw == canonical(producer), "producer-canonical")
    require(
        producer["schema"] == PRODUCER_SCHEMA
        and producer["state"] == "CAPTURE_COMPLETE"
        and producer["actual_mount"] is False
        and producer["physical_gpu"] is False
        and producer["upload"] is False,
        "producer-state",
    )
    require(all(producer[key] == scope[key] for key in ("repo", "head", "lane")), "producer-scope")
    require(producer["scope_sha256"] == digest(canonical(scope)), "producer-scope-hash")
    sha(producer["config_sha256"])
    require(
        isinstance(producer["tools"], dict)
        and bool(producer["tools"])
        and digest(canonical(producer["tools"])) == scope["compiler"]["toolchain_sha256"],
        "producer-toolchain",
    )
    require(uint(producer["profile_count"], ROLE_CAP) > 0, "producer-profile-count")
    require(uint(producer["profile_bytes"], 512 * 1024 * 1024) > 0, "producer-profile-bytes")
    require(len(scope["profile_inputs"]) == 1, "producer-merged-profile-count")
    keys(producer["profdata"], ("bytes", "sha256"))
    uint(producer["profdata"]["bytes"], OBJECT_CAP)
    sha(producer["profdata"]["sha256"])
    require(
        producer["profdata"] == {k: scope["profile_inputs"][0][k] for k in ("bytes", "sha256")},
        "producer-profile-identity",
    )
    keys(producer["tests"], ("registered", "passed", "skipped"))
    for name in ("registered", "passed", "skipped"):
        require(uint(producer["tests"][name], ROLE_CAP) == len(scope[name + "_tests"]), "producer-test-count")
    for key, data in (("empty", empty_raw), ("observed", measured_raw)):
        keys(producer[key], ("bytes", "sha256"))
        uint(producer[key]["bytes"], REPORT_CAP)
        sha(producer[key]["sha256"])
        require(producer[key] == {"bytes": len(data), "sha256": digest(data)}, "producer-report-identity")


def validate_reports(scope, empty_raw, measured_raw, producer_raw):
    verify_producer(scope, producer_raw, empty_raw, measured_raw)
    empty, empty_records = parse_lcov(empty_raw, scope, True)
    measured, measured_records = parse_lcov(measured_raw, scope, False)
    require(empty.keys() == measured.keys(), "profile-source-roster")
    evidence = []
    discrepancy_paths = []
    mapped = set()
    for path in sorted(empty):
        before, after = empty[path], measured[path]
        require(before.geometry() == after.geometry(), "profile-geometry")
        require(native_denominator(before) == native_denominator(after), "profile-native-denominator")
        mismatch = any(row["native"] != row["detail"] for rec in (before, after) for row in rec.raw_records)
        if mismatch:
            discrepancy_paths.append(path)
        eu, mu = detail_counts(before), detail_counts(after)
        if mu["LF"] or mu["BRF"] or any(native_denominator(after)):
            mapped.add(path)
        evidence.append(
            {
                "path": path,
                "empty_records": before.raw_records,
                "measured_records": after.raw_records,
                "empty_unique": eu,
                "measured_unique": mu,
                "summary_discrepancy": mismatch,
            }
        )
    # Stable provider definition for every LLVM lane, not a conditional
    # change based on coverage score or native/detail agreement. Exact native
    # branch and raw detail scalars remain separate local evidence.
    branches_uploaded = scope["compiler"]["id"] == "gcc"
    output = []
    per_file = []
    without_lines = []
    for path in sorted(mapped):
        after = measured[path]
        detail = detail_counts(after)
        lf, lh = detail["LF"], detail["LH"]
        bf, bh = detail["BRF"], detail["BRH"]
        if not branches_uploaded and lf == 0:
            without_lines.append(path)
            continue
        output.append(f"SF:{path}")
        output.extend(f"DA:{line},{count}" for line, count in sorted(after.lines.items()))
        if branches_uploaded:
            output.extend(
                f"BRDA:{line},{pair},{branch},{'-' if count is None else count}"
                for (line, pair, branch), count in sorted(after.branches.items())
            )
            output.extend((f"BRF:{bf}", f"BRH:{bh}"))
        output.extend((f"LF:{lf}", f"LH:{lh}", "end_of_record"))
        per_file.append(
            {
                "path": path,
                "lines": lf,
                "lines_hit": lh,
                "branches": bf if branches_uploaded else None,
                "branches_hit": bh if branches_uploaded else None,
                "function_rows": len(after.functions),
                "function_rows_hit": sum(map(hit, after.calls.values())),
            }
        )
    totals = {
        key: sum(row[key] for row in per_file) for key in ("lines", "lines_hit", "function_rows", "function_rows_hit")
    }
    for key in ("branches", "branches_hit"):
        totals[key] = sum(row[key] for row in per_file) if branches_uploaded else None
    require(totals["lines"] > 0 and totals["lines_hit"] > 0, "no-executed-lines")
    contents = ("\n".join(output) + "\n").encode("ascii")
    require(len(contents) <= REPORT_CAP, "canonical-report-cap")
    profile = {
        k: v
        for k, v in scope.items()
        if k not in ("registered_tests", "passed_tests", "skipped_tests", "profile_inputs")
    }
    receipt = {
        "schema": RECEIPT_SCHEMA,
        "repo": scope["repo"],
        "head": scope["head"],
        "lane": scope["lane"],
        "run": scope["run"],
        "compiler": scope["compiler"],
        "profile_sha256": digest(canonical(profile)),
        "profile_inputs": scope["profile_inputs"],
        "profile_inputs_sha256": digest(canonical(scope["profile_inputs"])),
        "scope_sha256": digest(canonical(scope)),
        "producer_sha256": digest(producer_raw),
        "empty_sha256": digest(empty_raw),
        "empty_bytes": len(empty_raw),
        "measured_sha256": digest(measured_raw),
        "measured_bytes": len(measured_raw),
        "report_sha256": digest(contents),
        "report_bytes": len(contents),
        "empty_records": empty_records,
        "measured_records": measured_records,
        "coverage_mode": "line-branch" if branches_uploaded else "line-only-unique-da",
        "branches_uploaded": branches_uploaded,
        "summary_discrepancy_paths": discrepancy_paths,
        "native_and_detail_files": evidence,
        "files": per_file,
        "totals": totals,
        "compiled_without_mapping": sorted(set(scope["compiled_sources"]) - mapped),
        "mapped_without_uploaded_lines": without_lines,
        "uncompiled_sources": scope["uncompiled_sources"],
        "source_inventory_count": len(scope["source_files"]),
        "compiled_source_count": len(scope["compiled_sources"]),
        "registered_tests": scope["registered_tests"],
        "passed_tests": scope["passed_tests"],
        "skipped_tests": scope["skipped_tests"],
        "counts_scoped_to_one_profile": True,
        "carryforward_allowed": False,
        "freshness_verified_here": False,
        "functions_uploaded": False,
        "build_execution_verified_here": False,
        "upload_performed": False,
    }
    receipt_raw = canonical(receipt)
    require(len(receipt_raw) <= SCOPE_CAP, "receipt-cap")
    return contents, receipt_raw


def write_new(path, data):
    path = Path(path).absolute()
    directory(path.parent)
    flags = os.O_WRONLY | os.O_CREAT | os.O_EXCL | getattr(os, "O_BINARY", 0) | getattr(os, "O_NOFOLLOW", 0)
    fd = os.open(path, flags, 0o600)
    try:
        offset = 0
        while offset < len(data):
            n = os.write(fd, data[offset : offset + 65536])
            require(n > 0, "output-short")
            offset += n
        os.fsync(fd)
    finally:
        os.close(fd)
    n, observed, _, _ = regular_read(path, len(data))
    require(n == len(data) and observed == digest(data), "output-content")


def run(args):
    _, _, _, scope_raw = regular_read(args.scope, SCOPE_CAP, True)
    scope = parse_scope(scope_raw)
    verify_roles(scope, args.source_root, args.build_root)
    _, _, _, empty = regular_read(args.empty, REPORT_CAP, True)
    _, _, _, measured = regular_read(args.measured, REPORT_CAP, True)
    _, _, _, producer = regular_read(args.producer, SCOPE_CAP, True)
    contents, receipt = validate_reports(scope, empty, measured, producer)
    out, evidence = Path(args.output).absolute(), Path(args.receipt).absolute()
    require(out.parent == evidence.parent and out != evidence, "output-paths")
    directory(out.parent)
    source_root = Path(args.source_root).absolute()
    require(
        out.parent != source_root
        and source_root not in out.parent.parents
        and not os.path.lexists(out)
        and not os.path.lexists(evidence),
        "output-exists",
    )
    # Receipt first, then report. The caller must upload only on successful
    # exit and exact receipt/report hashes. A failed write is never eligible.
    write_new(evidence, receipt)
    write_new(out, contents)
    result = json.loads(receipt)
    return result["coverage_mode"], len(result["summary_discrepancy_paths"])


# Opt-in grouped Linux LLVM route. No cross-binary branch/function fusion.
GROUP_SCOPE_SCHEMA = "flitz-native-coverage-scope-v2"
GROUP_PRODUCER_SCHEMA = "flitz-native-coverage-producer-v2"
GROUP_INVENTORY_SCHEMA = "flitz-coverage-source-inventory-v2"
GROUP_RECEIPT_SCHEMA = "flitz-native-coverage-receipt-v3"
GROUP_ATTRIBUTION = "LANE_ONLY_NOT_PER_TEST"
GROUP_LIMIT = 128
GROUP_RAW_LIMIT = 4000
GROUP_RAW_CAP = 64 * 1024 * 1024
GROUP_PROFILE_CAP = 512 * 1024 * 1024
GROUP_NATIVE_CAP = 16 * 1024 * 1024
GROUP_NATIVE_FILES = 12000
GROUP_NATIVE_METRICS = ("branches", "functions", "instantiations", "lines", "mcdc", "regions")
GROUP_ID = re.compile(r"[0-9a-f]{40}\Z")
GROUP_RAW_NAME = re.compile(r"([0-9a-f]{40})-([0-9]{1,20})_0-([0-9]{1,20})\.profraw\Z")


def group_json(raw, cap, reason):
    require(type(raw) is bytes and 0 < len(raw) <= cap, reason)
    try:
        value = json.loads(
            raw.decode("ascii"),
            object_pairs_hook=unique_object,
            parse_constant=reject_constant,
            parse_float=reject_constant,
        )
    except (UnicodeError, json.JSONDecodeError, RecursionError) as exc:
        raise Refusal(reason) from exc
    require(raw == canonical(value), reason)
    return value


def group_id(value):
    require(type(value) is str and GROUP_ID.fullmatch(value) and value != "0" * 40, "group-build-id")
    return value


def group_pin4(value, cap, minimum=1):
    require(type(value) is list and len(value) == 4, "group-pin4")
    require(uint(value[0], cap) >= minimum, "group-pin4-extent")
    sha(value[1])
    require(type(value[2]) is str and GROUP_ID.fullmatch(value[2]) is not None, "group-native-git-pin")
    sha(value[3])
    return value


def group_data_pin4(data):
    """Git digests are compatibility identifiers, not security authenticators."""
    prefix = f"blob {len(data)}\0".encode("ascii")
    return [
        len(data),
        digest(data),
        hashlib.new("sha1", prefix + data, usedforsecurity=False).hexdigest(),
        digest(prefix + data),
    ]


def parse_group_scope(raw):
    scope = group_json(raw, SCOPE_CAP, "group-scope-json")
    keys(
        scope,
        (
            "schema",
            "repo",
            "head",
            "lane",
            "run",
            "compiler",
            "source_files",
            "compiled_sources",
            "uncompiled_sources",
            "objects",
            "group_roster",
            "static_objects",
            "test_attribution",
            "registered_tests",
            "passed_tests",
            "skipped_tests",
        ),
    )
    require(scope["schema"] == GROUP_SCOPE_SCHEMA and scope["test_attribution"] == GROUP_ATTRIBUTION, "group-schema")
    require(scope["repo"] in ("FlitzZip", "FlitzFS", "FlitzRAM"), "repo")
    require(type(scope["head"]) is str and GROUP_ID.fullmatch(scope["head"]) is not None, "head-native-width")
    label(scope["lane"])
    run = scope["run"]
    keys(run, ("id", "attempt", "job"))
    label(run["id"])
    require(uint(run["attempt"], (1 << 31) - 1) > 0, "run-attempt")
    label(run["job"])
    compiler = scope["compiler"]
    keys(compiler, ("id", "version", "flags_sha256", "toolchain_sha256"))
    require(compiler["id"] == "clang", "group-compiler")
    safe_text(compiler["version"], 128)
    sha(compiler["flags_sha256"])
    sha(compiler["toolchain_sha256"])
    sources, objects = scope["source_files"], scope["objects"]
    require(type(sources) is list and 0 < len(sources) <= ROLE_CAP, "sources")
    require(type(objects) is list and 0 < len(objects) <= ROLE_CAP, "objects")
    for row in sources:
        keys(row, ("path", "sha256", "bytes", "lines", "class"))
        relative_name(row["path"])
        sha(row["sha256"])
        uint(row["bytes"], SOURCE_CAP)
        uint(row["lines"], ROW_CAP)
        require(row["class"] == "maintained", "source-class")
    for row in objects:
        keys(row, ("path", "sha256", "bytes"))
        relative_name(row["path"])
        sha(row["sha256"])
        require(uint(row["bytes"], OBJECT_CAP) > 0, "empty-object")
    all_sources = sorted_paths([r["path"] for r in sources])
    object_paths = sorted_paths([r["path"] for r in objects])
    require(sum(r["bytes"] for r in sources) <= SOURCE_CAP, "source-cap")
    require(sum(r["bytes"] for r in objects) <= OBJECT_CAP, "object-profile-cap")
    compiled = sorted_paths(scope["compiled_sources"])
    uncompiled = sorted_paths(scope["uncompiled_sources"])
    require(
        bool(compiled) and not set(compiled) & set(uncompiled) and set(compiled) | set(uncompiled) == set(all_sources),
        "source-partition",
    )
    registered = sorted_unique(scope["registered_tests"], lambda x: safe_text(x, 512))
    passed = sorted_unique(scope["passed_tests"], lambda x: safe_text(x, 512))
    skipped = sorted_unique(scope["skipped_tests"], lambda x: safe_text(x, 512))
    require(
        bool(passed) and not set(passed) & set(skipped) and set(passed) | set(skipped) == set(registered),
        "test-partition",
    )
    roster = scope["group_roster"]
    require(type(roster) is list and 0 < len(roster) <= GROUP_LIMIT, "group-roster")
    object_map = {r["path"]: r for r in objects}
    for row in roster:
        keys(row, ("binary_path", "binary_pin4", "build_id"))
        name = relative_name(row["binary_path"])
        group_id(row["build_id"])
        pin = group_pin4(row["binary_pin4"], OBJECT_CAP)
        require(
            name in object_map and pin[:2] == [object_map[name]["bytes"], object_map[name]["sha256"]],
            "group-binary-object",
        )
    binaries = sorted_paths([r["binary_path"] for r in roster])
    require(len({r["build_id"] for r in roster}) == len(roster), "group-id-duplicate")
    static = sorted_paths(scope["static_objects"])
    require(
        not set(binaries) & set(static) and set(binaries) | set(static) == set(object_paths), "group-object-partition"
    )
    return scope


def group_inventory_name(value):
    # Full Git metadata includes suffix-exempt internal spaces. The stricter
    # relative_name convention still applies to every actual measured source.
    require(
        type(value) is str and 0 < len(value) <= 1024 and re.fullmatch(r"[A-Za-z0-9._ +/@-]+", value) is not None,
        "group-inventory-path",
    )
    require(
        all(
            p not in ("", ".", "..") and p.casefold() != ".git" and not p.endswith((" ", ".")) for p in value.split("/")
        ),
        "group-inventory-path",
    )
    return value


def verify_group_inventory(scope, raw):
    inventory = group_json(raw, SCOPE_CAP, "group-inventory-json")
    keys(
        inventory,
        (
            "schema",
            "repo",
            "head",
            "lane",
            "run",
            "files",
            "compiled_maintained_native",
            "uncompiled_maintained_native",
            "default_build_graph",
            "tracked_source_universe",
            "all_other_languages_and_platforms_not_counted",
        ),
    )
    require(
        inventory["schema"] == GROUP_INVENTORY_SCHEMA
        and inventory["all_other_languages_and_platforms_not_counted"] is True
        and all(inventory[k] == scope[k] for k in ("repo", "head", "lane", "run")),
        "group-inventory-scope",
    )
    require(
        inventory["compiled_maintained_native"] == scope["compiled_sources"]
        and inventory["uncompiled_maintained_native"] == scope["uncompiled_sources"],
        "group-inventory-partition",
    )
    universe = inventory["tracked_source_universe"]
    keys(
        universe,
        (
            "schema",
            "head",
            "tree",
            "tree_roster_sha256",
            "index_roster_sha256",
            "tracked",
            "classified",
            "suffix_exempt",
            "rows",
            "all_tracked_head_index_exact",
        ),
    )
    require(
        universe["schema"] == "flitz-tracked-source-universe-v1"
        and universe["head"] == scope["head"]
        and universe["all_tracked_head_index_exact"] is True,
        "group-tracked-universe",
    )
    group_id(universe["tree"])
    sha(universe["tree_roster_sha256"])
    sha(universe["index_roster_sha256"])
    rows = universe["rows"]
    require(type(rows) is list and 0 < len(rows) <= ROLE_CAP, "group-universe-roster")
    tracked = {}
    for row in rows:
        keys(row, ("path", "mode", "git", "language", "class"))
        path = group_inventory_name(row["path"])
        require(
            path not in tracked
            and row["mode"] in ("100644", "100755")
            and type(row["git"]) is str
            and GROUP_ID.fullmatch(row["git"]) is not None,
            "group-universe-row",
        )
        require(
            (row["language"] is None and row["class"] == "suffix-exempt")
            or (
                row["language"] in ("native", "python", "other")
                and row["class"] in ("maintained", "test", "vendor", "generated", "other")
            ),
            "group-universe-class",
        )
        tracked[path] = row
    require(
        list(tracked) == sorted(tracked) and len({p.casefold() for p in tracked}) == len(tracked),
        "group-universe-alias",
    )
    code = {p: r for p, r in tracked.items() if r["language"] is not None}
    require(
        uint(universe["tracked"], ROLE_CAP) == len(tracked)
        and uint(universe["classified"], ROLE_CAP) == len(code)
        and uint(universe["suffix_exempt"], ROLE_CAP) == len(tracked) - len(code),
        "group-universe-counts",
    )
    files = inventory["files"]
    require(type(files) is list and len(files) == len(code), "group-inventory-count")
    got = {}
    maintained = []
    for row in files:
        keys(
            row,
            (
                "path",
                "git",
                "class",
                "language",
                "sha256",
                "bytes",
                "lines",
                "git_attributes",
                "normalization",
                "native_sha256",
                "native_bytes",
            ),
        )
        path = group_inventory_name(row["path"])
        require(
            path in code and path not in got and all(row[k] == code[path][k] for k in ("git", "class", "language")),
            "group-inventory-row",
        )
        attrs = row["git_attributes"]
        keys(attrs, ("text", "eol"))
        require(
            attrs["text"] in ("set", "unset", "auto", "unspecified")
            and attrs["eol"] in ("lf", "crlf", "unset", "unspecified"),
            "group-inventory-attrs",
        )
        if row["class"] in ("vendor", "generated"):
            require(
                all(
                    row[k] is None
                    for k in ("sha256", "bytes", "lines", "normalization", "native_sha256", "native_bytes")
                ),
                "group-opaque-role",
            )
        else:
            sha(row["sha256"])
            sha(row["native_sha256"])
            uint(row["bytes"], SOURCE_CAP)
            uint(row["native_bytes"], SOURCE_CAP)
            uint(row["lines"], ROW_CAP)
            if row["normalization"] == "raw":
                require(
                    [row["native_bytes"], row["native_sha256"]] == [row["bytes"], row["sha256"]], "group-source-native"
                )
            else:
                require(
                    row["normalization"] == "explicit-crlf"
                    and attrs["text"] in ("set", "auto")
                    and attrs["eol"] == "crlf"
                    and row["native_bytes"] < row["bytes"],
                    "group-source-native",
                )
        got[path] = row
        if row["class"] == "maintained" and row["language"] == "native":
            maintained.append({k: row[k] for k in ("path", "sha256", "bytes", "lines", "class")})
    require(list(got) == sorted(code) and maintained == scope["source_files"], "group-inventory-maintained-roster")
    graph = inventory["default_build_graph"]
    keys(graph, ("input_count", "input_sha256", "build_ninja_sha256", "instrumented_targets", "counts"))
    require(uint(graph["input_count"], 200000) > 0, "group-default-graph")
    sha(graph["input_sha256"])
    sha(graph["build_ninja_sha256"])
    targets = graph["instrumented_targets"]
    require(type(targets) is list and 0 < len(targets) <= ROLE_CAP, "group-default-graph")
    states = ("default-built", "configured-not-default", "object-library-deps-only")
    counts = dict.fromkeys(states, 0)
    digests = []
    built = 0
    for row in targets:
        keys(row, ("target_sha256", "source_roles", "artifact_count", "status"))
        digests.append(sha(row["target_sha256"]))
        names = sorted_unique(row["source_roles"], group_inventory_name)
        require(
            names and all(n in got and got[n]["class"] in ("maintained", "test") for n in names), "group-graph-role"
        )
        require(row["status"] in states, "group-graph-state")
        count = uint(row["artifact_count"], ROLE_CAP)
        require((count == 0) == (row["status"] == "object-library-deps-only"), "group-graph-artifact")
        counts[row["status"]] += 1
        if row["status"] == "default-built":
            built += count
    keys(graph["counts"], states)
    for state in states:
        uint(graph["counts"][state], ROLE_CAP)
    require(
        digests == sorted(set(digests)) and graph["counts"] == counts and built == len(scope["objects"]),
        "group-graph-roster",
    )
    return inventory


def group_native_counts(summary):
    keys(summary, GROUP_NATIVE_METRICS)
    counts = {}
    for kind in GROUP_NATIVE_METRICS:
        row = summary[kind]
        extra = kind in ("branches", "mcdc", "regions")
        keys(row, ("count", "covered", "percent", "notcovered") if extra else ("count", "covered", "percent"))
        count = uint(row["count"], (1 << 63) - 1)
        covered = uint(row["covered"], count)
        require(type(row["percent"]) in (int, float) and 0 <= row["percent"] <= 100, "group-native-percent")
        if extra:
            require(uint(row["notcovered"], count) == count - covered, "group-native-notcovered")
        counts[kind] = [count, covered]
    return counts


def group_native_summary(raw):
    # This is the actual LLVM summary-only JSON wire (not our canonical JSON).
    # Integers are checked separately; no float or bool may enter denominators.
    require(type(raw) is bytes and 0 < len(raw) <= GROUP_NATIVE_CAP, "group-native-summary-wire")
    try:
        value = json.loads(raw.decode("utf-8"), object_pairs_hook=unique_object, parse_constant=reject_constant)
    except (UnicodeError, ValueError, RecursionError) as exc:
        raise Refusal("group-native-summary-wire") from exc
    keys(value, ("data", "type", "version"))
    require(
        value["type"] == "llvm.coverage.json.export"
        and value["version"] == "3.1.0"
        and type(value["data"]) is list
        and len(value["data"]) == 1,
        "group-native-summary-schema",
    )
    export = value["data"][0]
    keys(export, ("files", "totals"))
    files = export["files"]
    require(type(files) is list and len(files) <= GROUP_NATIVE_FILES, "group-native-summary-roster")
    names = {}
    for row in files:
        keys(row, ("filename", "summary"))
        name = row["filename"]
        require(
            type(name) is str
            and 0 < len(name.encode("utf-8")) <= 4096
            and all(c not in name for c in ("\0", "\r", "\n"))
            and name not in names,
            "group-native-summary-roster",
        )
        names[name] = group_native_counts(row["summary"])
    require(list(names) == sorted(names), "group-native-summary-roster")
    totals = group_native_counts(export["totals"])
    require(
        all(totals[k] == [sum(row[k][i] for row in names.values()) for i in (0, 1)] for k in GROUP_NATIVE_METRICS),
        "group-native-totals",
    )
    return names, totals


def group_native_pair(before, after):
    keys(before, GROUP_NATIVE_METRICS)
    keys(after, GROUP_NATIVE_METRICS)
    for metric in GROUP_NATIVE_METRICS:
        a, b = before[metric], after[metric]
        require(type(a) is list and type(b) is list and len(a) == len(b) == 2, "group-native-count-shape")
        denominator = uint(a[0], (1 << 63) - 1)
        require(uint(a[1], denominator) == 0 and uint(b[0], (1 << 63) - 1) == denominator, "group-native-summary-pair")
        uint(b[1], denominator)


def group_native_roles(scope, inventory, group):
    # Validate the producer's compact role claim before any source filesystem
    # access. The raw native summaries must independently reproduce it later.
    tracked = {r["path"]: r for r in inventory["tracked_source_universe"]["rows"]}
    compiled = set(scope["compiled_sources"])
    partition = group["native_source_partition"]
    require(type(partition) is list and len(partition) <= GROUP_NATIVE_FILES, "group-native-partition-roster")
    paths = []
    mapped = []
    for row in partition:
        keys(row, ("path", "git", "class", "language", "empty", "measured"))
        path = group_inventory_name(row["path"])
        require(
            path in tracked and all(row[k] == tracked[path][k] for k in ("git", "class", "language")),
            "group-native-partition-identity",
        )
        require(
            row["language"] == "native" and row["class"] in ("maintained", "test", "vendor", "generated"),
            "group-native-source-class",
        )
        if row["class"] == "maintained":
            require(path in compiled, "group-native-maintained-uncompiled")
            mapped.append(path)
        group_native_pair(row["empty"], row["measured"])
        paths.append(path)
    require(paths == sorted(set(paths)), "group-native-partition-roster")
    require(
        group["mapped_maintained_sources"] == mapped and group["no_maintained_mapping"] is (not mapped),
        "group-native-maintained-roster",
    )
    return mapped


def group_reparse_native(scope, inventory, source_root, group, read_report):
    # Accept only the exact tracked spelling or its exact current source-root
    # absolute counterpart; no Path.resolve, glob, suffix match or external lookup.
    source = Path(source_root)
    require(source.is_absolute() and source.as_posix() != "/" and ".." not in source.parts, "group-native-root")
    tracked = {r["path"]: r for r in inventory["tracked_source_universe"]["rows"]}
    compiled = set(scope["compiled_sources"])
    names = {}
    for path in tracked:
        for spelling in (path, source.as_posix() + "/" + path):
            require(names.setdefault(spelling, path) == path, "group-native-source-alias")
    raw = []
    for key in ("native_summary_empty", "native_summary_measured"):
        ref = group[key]
        body = read_report(ref, GROUP_NATIVE_CAP, 1)
        require(
            type(body) is bytes and 0 < len(body) <= GROUP_NATIVE_CAP and group_data_pin4(body) == ref["pin4"],
            "group-native-summary-pin",
        )
        raw.append(group_native_summary(body))
    (before, before_totals), (after, after_totals) = raw
    require(before.keys() == after.keys(), "group-native-summary-pair-roster")
    group_native_pair(before_totals, after_totals)
    joined = {}
    for spelling in before:
        require(spelling in names, "group-native-source-unbound")
        path = names[spelling]
        require(path not in joined, "group-native-source-alias")
        row = tracked[path]
        require(
            row["language"] == "native" and row["class"] in ("maintained", "test", "vendor", "generated"),
            "group-native-source-class",
        )
        if row["class"] == "maintained":
            require(path in compiled, "group-native-maintained-uncompiled")
        group_native_pair(before[spelling], after[spelling])
        joined[path] = {k: row[k] for k in ("path", "git", "class", "language")} | {
            "empty": before[spelling],
            "measured": after[spelling],
        }
    partition = [joined[path] for path in sorted(joined)]
    require(partition == group["native_source_partition"], "group-native-partition-reparse")
    mapped = [path for path in sorted(joined) if joined[path]["class"] == "maintained"]
    require(
        mapped == group["mapped_maintained_sources"] and group["no_maintained_mapping"] is (not mapped),
        "group-native-maintained-roster",
    )
    return joined, mapped


def verify_group_producer(scope, raw, inventory_raw, inventory):
    producer = group_json(raw, SCOPE_CAP, "group-producer-json")
    keys(
        producer,
        (
            "schema",
            "state",
            "repo",
            "head",
            "lane",
            "run",
            "compiler",
            "config_sha256",
            "tools",
            "profile_count",
            "profile_bytes",
            "guard_accounted_bytes",
            "scope_sha256",
            "inventory_sha256",
            "groups",
            "tests",
            "actual_mount",
            "physical_gpu",
            "upload",
            "test_attribution",
        ),
    )
    require(
        producer["schema"] == GROUP_PRODUCER_SCHEMA
        and producer["state"] == "CAPTURE_COMPLETE"
        and producer["actual_mount"] is False
        and producer["physical_gpu"] is False
        and producer["upload"] is False
        and producer["test_attribution"] == GROUP_ATTRIBUTION,
        "group-producer-state",
    )
    require(all(producer[k] == scope[k] for k in ("repo", "head", "lane", "run", "compiler")), "group-producer-scope")
    require(
        producer["scope_sha256"] == digest(canonical(scope)) and producer["inventory_sha256"] == digest(inventory_raw),
        "group-producer-pin",
    )
    sha(producer["config_sha256"])
    require(
        type(producer["tools"]) is dict
        and bool(producer["tools"])
        and digest(canonical(producer["tools"])) == scope["compiler"]["toolchain_sha256"],
        "producer-toolchain",
    )
    keys(producer["tests"], ("registered", "passed", "skipped"))
    for name in ("registered", "passed", "skipped"):
        require(uint(producer["tests"][name], ROLE_CAP) == len(scope[name + "_tests"]), "producer-test-count")
    groups = producer["groups"]
    require(type(groups) is list and len(groups) == len(scope["group_roster"]), "group-producer-roster")
    compiled = set(scope["compiled_sources"])
    whitelist = [
        {"path": row["path"], "sha256": row["sha256"]} for row in scope["source_files"] if row["path"] in compiled
    ]
    work_paths = set()
    raw_count = raw_bytes = 0
    lower = sum(r["bytes"] for r in scope["objects"])

    def admit_ref(ref, expected_path, cap, minimum=1):
        keys(ref, ("path", "pin4"))
        path = relative_name(ref["path"])
        require(path == expected_path and path.casefold() not in work_paths, "group-private-path")
        work_paths.add(path.casefold())
        return group_pin4(ref["pin4"], cap, minimum)[0]

    for index, (group, role) in enumerate(zip(groups, scope["group_roster"], strict=True)):
        keys(
            group,
            (
                "binary_path",
                "binary_pin4",
                "build_id",
                "raw_profiles",
                "merged_profile",
                "empty_lcov",
                "measured_lcov",
                "source_whitelist",
                "native_summary_empty",
                "native_summary_measured",
                "native_source_partition",
                "mapped_maintained_sources",
                "no_maintained_mapping",
            ),
        )
        require({k: group[k] for k in role} == role and group["source_whitelist"] == whitelist, "group-producer-role")
        raw_profiles = group["raw_profiles"]
        require(type(raw_profiles) is list and 0 < len(raw_profiles) <= GROUP_RAW_LIMIT, "group-profile-missing")
        raw_names = []
        for profile in raw_profiles:
            keys(profile, ("path", "pin4", "build_id"))
            path = relative_name(profile["path"])
            parts = path.split("/")
            require(len(parts) == 2 and parts[0] == "profiles", "group-private-path")
            match = GROUP_RAW_NAME.fullmatch(parts[1])
            require(match is not None and match[1] == group["build_id"] == profile["build_id"], "group-profile-id")
            number(match[2])
            require(number(match[3], (1 << 31) - 1) > 0, "group-profile-pid")
            size = admit_ref({"path": path, "pin4": profile["pin4"]}, path, GROUP_RAW_CAP)
            raw_names.append(path)
            raw_count += 1
            raw_bytes += size
        require(raw_names == sorted(set(raw_names)), "group-profile-order")
        folder = f"profile-groups/group-{index:03d}/"
        lower += admit_ref(group["merged_profile"], folder + "merged.profdata", GROUP_PROFILE_CAP)
        empty_size = admit_ref(group["empty_lcov"], folder + "empty.lcov", REPORT_CAP, 0)
        measured_size = admit_ref(group["measured_lcov"], folder + "measured.lcov", REPORT_CAP, 0)
        mapped = group_native_roles(scope, inventory, group)
        require((empty_size == 0) == (measured_size == 0) == (not mapped), "group-empty-map-pair")
        lower += empty_size + measured_size
        lower += admit_ref(group["native_summary_empty"], folder + "empty.native.json", GROUP_NATIVE_CAP)
        lower += admit_ref(group["native_summary_measured"], folder + "measured.native.json", GROUP_NATIVE_CAP)
    require(
        0 < raw_count <= GROUP_RAW_LIMIT
        and 0 < raw_bytes <= GROUP_PROFILE_CAP
        and uint(producer["profile_count"], GROUP_RAW_LIMIT) == raw_count
        and uint(producer["profile_bytes"], GROUP_PROFILE_CAP) == raw_bytes,
        "group-profile-totals",
    )
    require(0 < lower + raw_bytes <= uint(producer["guard_accounted_bytes"], OBJECT_CAP), "group-accounted-bytes")
    return producer


def group_elf_id(read_at, size):
    """Independently join a Linux x64 executable's GNU build ID to its group."""
    require(type(size) is int and 64 <= size <= OBJECT_CAP, "group-elf-extent")

    def get(offset, extent):
        require(0 <= offset <= size and 0 <= extent <= size - offset, "group-elf-range")
        raw = read_at(offset, extent)
        require(type(raw) is bytes and len(raw) == extent, "group-elf-short")
        return raw

    def le(raw, start, extent):
        return int.from_bytes(raw[start : start + extent], "little")

    header = get(0, 64)
    require(
        header[:7] == b"\x7fELF\x02\x01\x01"
        and le(header, 16, 2) in (2, 3)
        and le(header, 18, 2) == 62
        and le(header, 20, 4) == 1
        and le(header, 52, 2) == 64
        and le(header, 54, 2) == 56,
        "group-elf-header",
    )
    phoff, phnum = le(header, 32, 8), le(header, 56, 2)
    require(phoff >= 64 and 0 < phnum <= 128, "group-elf-program-table")
    table = get(phoff, phnum * 56)
    notes = []
    for i in range(phnum):
        ph = table[i * 56 : (i + 1) * 56]
        if le(ph, 0, 4) != 4:
            continue
        off, extent, align = le(ph, 8, 8), le(ph, 32, 8), le(ph, 48, 8)
        require(
            phoff + len(table) <= off
            and 0 < extent <= 1024 * 1024
            and align in (4, 8)
            and off % align == 0
            and extent <= size - off,
            "group-elf-note",
        )
        notes.append((off, extent, align))
    notes.sort()
    require(
        bool(notes)
        and sum(x[1] for x in notes) <= 1024 * 1024
        and all(a[0] + a[1] <= b[0] for a, b in zip(notes[:-1], notes[1:], strict=True)),
        "group-elf-note-roster",
    )
    build_ids = []
    for off, extent, align in notes:
        segment = get(off, extent)
        pos = 0
        while pos < extent:
            require(extent - pos >= 12, "group-elf-note-header")
            namesize, descsize, kind = (le(segment, pos + k, 4) for k in (0, 4, 8))
            ns = pos + 12
            ds = (ns + namesize + align - 1) // align * align
            end = (ds + descsize + align - 1) // align * align
            require(ns + namesize <= ds <= end <= extent and ds + descsize <= end, "group-elf-note-extent")
            if kind == 3 and segment[ns : ns + namesize] == b"GNU\0":
                require(descsize == 20, "group-elf-build-id-size")
                build_ids.append(group_id(segment[ds : ds + descsize].hex()))
            pos = end
    require(len(build_ids) == 1, "group-elf-build-id-roster")
    return build_ids[0]


def group_read(path, expected, cap, retain=False, binary_id=None, minimum=1):
    """Read an exact private group role twice, with Git compatibility pins."""
    group_pin4(expected, cap, minimum)
    path, initial = regular(path)
    require(initial.st_nlink == 1 and initial.st_size == expected[0], "group-file-extent")
    flags = os.O_RDONLY | os.O_NOFOLLOW | os.O_NONBLOCK | os.O_CLOEXEC
    fd = os.open(path, flags)
    result = None
    try:
        require(mark(initial) == mark(os.fstat(fd)), "group-file-identity")
        prefix = f"blob {initial.st_size}\0".encode("ascii")
        for attempt in range(2):
            h, g = hashlib.sha256(), hashlib.sha256(prefix)
            native = hashlib.new("sha1", prefix, usedforsecurity=False)
            offset = 0
            data = bytearray() if retain and not attempt else None
            while offset < initial.st_size:
                part = os.pread(fd, min(65536, initial.st_size - offset), offset)
                require(bool(part), "group-file-short")
                h.update(part)
                g.update(part)
                native.update(part)
                offset += len(part)
                if data is not None:
                    data.extend(part)
            require(os.pread(fd, 1, offset) == b"", "group-file-extra")
            require([offset, h.hexdigest(), native.hexdigest(), g.hexdigest()] == expected, "group-file-pin")
            require(mark(initial) == mark(os.fstat(fd)) == mark(regular(path)[1]), "group-file-change")
            if data is not None:
                result = bytes(data)
            if binary_id is not None and not attempt:
                require(
                    group_elf_id(lambda off, n: os.pread(fd, n, off), initial.st_size) == binary_id,
                    "group-file-build-id",
                )
    finally:
        os.close(fd)
    return result, mark(initial)


def validate_group_reports(scope, producer_raw, inventory_raw, read_report, source_root):
    inventory = verify_group_inventory(scope, inventory_raw)
    producer = verify_group_producer(scope, producer_raw, inventory_raw, inventory)
    groups = []
    lines = {}
    mapped = set()
    discrepancies = set()
    line_rows = 0
    evidence_bytes = 0
    for group in producer["groups"]:
        native, declared = group_reparse_native(scope, inventory, source_root, group, read_report)
        evidence_bytes += len(canonical(group["native_source_partition"]))
        require(evidence_bytes <= SCOPE_CAP, "group-receipt-cap")
        raw = [read_report(group[key], REPORT_CAP, 0) for key in ("empty_lcov", "measured_lcov")]
        for data, key in zip(raw, ("empty_lcov", "measured_lcov"), strict=True):
            require(
                type(data) is bytes and len(data) <= REPORT_CAP and group_data_pin4(data) == group[key]["pin4"],
                "group-report-pin",
            )
        if not raw[0] and not raw[1]:
            empty, measured, empty_records, measured_records = {}, {}, 0, 0
        else:
            empty, empty_records = parse_lcov(raw[0], scope, True)
            measured, measured_records = parse_lcov(raw[1], scope, False)
        require(empty.keys() == measured.keys() == set(declared), "group-native-lcov-roster")
        evidence = []
        # An actual native map with no DA is not an unmapped compiled path.
        # Preserve its native zero/branch/function summary and explicit complement.
        group_mapped = set(declared)
        group_discrepancies = []
        group_lines = set()
        for path in sorted(empty):
            before, after = empty[path], measured[path]
            require(before.geometry() == after.geometry(), "group-profile-geometry")
            require(native_denominator(before) == native_denominator(after), "group-profile-native-denominator")
            mismatch = any(row["native"] != row["detail"] for rec in (before, after) for row in rec.raw_records)
            if mismatch:
                group_discrepancies.append(path)
            eu, mu = detail_counts(before), detail_counts(after)
            for rec, name in ((before, "empty"), (after, "measured")):
                authority = native[path][name]
                expected = {
                    "LF": authority["lines"][0],
                    "LH": authority["lines"][1],
                    "BRF": authority["branches"][0],
                    "BRH": authority["branches"][1],
                }
                require(all(item["native"] == expected for item in rec.raw_records), "group-native-lcov-summary")
            row = {
                "path": path,
                "empty_records": before.raw_records,
                "measured_records": after.raw_records,
                "empty_unique": eu,
                "measured_unique": mu,
                "summary_discrepancy": mismatch,
            }
            evidence_bytes += len(canonical(row))
            require(evidence_bytes <= SCOPE_CAP, "group-receipt-cap")
            evidence.append(row)
            if after.lines:
                group_lines.add(path)
                union = lines.setdefault(path, {})
                for line, count in after.lines.items():
                    if line not in union:
                        line_rows += 1
                        require(line_rows <= ROW_CAP, "group-line-union-cap")
                    union[line] = max(union.get(line, 0), count)
        mapped.update(group_mapped)
        discrepancies.update(group_discrepancies)
        groups.append(
            {
                **group,
                "empty_records": empty_records,
                "measured_records": measured_records,
                "native_and_detail_files": evidence,
                "summary_discrepancy_paths": group_discrepancies,
                "mapped_paths": sorted(group_mapped),
                "line_mapped_paths": sorted(group_lines),
            }
        )
    per_file = []
    output = []
    for path in sorted(lines):
        lf, lh = len(lines[path]), sum(map(hit, lines[path].values()))
        output.append(f"SF:{path}")
        output.extend(f"DA:{line},{count}" for line, count in sorted(lines[path].items()))
        output.extend((f"LF:{lf}", f"LH:{lh}", "end_of_record"))
        per_file.append(
            {
                "path": path,
                "lines": lf,
                "lines_hit": lh,
                "branches": None,
                "branches_hit": None,
                "function_rows": None,
                "function_rows_hit": None,
            }
        )
    totals = {key: sum(row[key] for row in per_file) for key in ("lines", "lines_hit")}
    totals.update(branches=None, branches_hit=None, function_rows=None, function_rows_hit=None)
    require(totals["lines"] > 0 and totals["lines_hit"] > 0, "no-executed-lines")
    contents = ("\n".join(output) + "\n").encode("ascii")
    require(len(contents) <= REPORT_CAP, "canonical-report-cap")
    profile = {k: v for k, v in scope.items() if k not in ("registered_tests", "passed_tests", "skipped_tests")}
    receipt = {
        "schema": GROUP_RECEIPT_SCHEMA,
        **{k: scope[k] for k in ("repo", "head", "lane", "run", "compiler")},
        "profile_sha256": digest(canonical(profile)),
        "group_roster_sha256": digest(canonical(scope["group_roster"])),
        "scope_sha256": digest(canonical(scope)),
        "producer_sha256": digest(producer_raw),
        "inventory_sha256": digest(inventory_raw),
        "report_sha256": digest(contents),
        "report_bytes": len(contents),
        "coverage_mode": "line-only-unique-da",
        "branches_uploaded": False,
        "summary_discrepancy_paths": sorted(discrepancies),
        "groups": groups,
        "files": per_file,
        "totals": totals,
        "compiled_without_mapping": sorted(set(scope["compiled_sources"]) - mapped),
        "mapped_without_uploaded_lines": sorted(mapped - set(lines)),
        "uncompiled_sources": scope["uncompiled_sources"],
        "source_inventory_count": len(scope["source_files"]),
        "compiled_source_count": len(scope["compiled_sources"]),
        **{k: scope[k] for k in ("registered_tests", "passed_tests", "skipped_tests")},
        **{k: producer[k] for k in ("profile_count", "profile_bytes", "guard_accounted_bytes")},
        "counts_scoped_to_one_profile": False,
        "group_scope": "per-binary-id-paired-unique-da",
        "test_attribution": GROUP_ATTRIBUTION,
        "carryforward_allowed": False,
        "freshness_verified_here": False,
        "functions_uploaded": False,
        "build_execution_verified_here": False,
        "upload_performed": False,
    }
    receipt_raw = canonical(receipt)
    require(len(receipt_raw) <= SCOPE_CAP, "receipt-cap")
    return contents, receipt_raw


def run_group(args):
    require(sys.platform == "linux", "group-platform")
    work, source, build = (directory(getattr(args, name)) for name in ("work_root", "source_root", "build_root"))
    require(
        build == work / "build" and source != work and source not in work.parents and work not in source.parents,
        "group-roots",
    )
    for option, name in (
        ("scope", "scope.json"),
        ("producer", "producer.json"),
        ("inventory", "coverage-inventory.json"),
        ("output", "coverage.lcov"),
        ("receipt", "coverage.receipt.json"),
    ):
        require(Path(getattr(args, option)).absolute() == work / name, "group-document-path")
    identities = {}
    used_ids = set()

    def hold(path, cap, retain=False):
        path, info = regular(path)
        key = (info.st_dev, info.st_ino)
        require(info.st_nlink == 1 and key not in used_ids, "group-role-alias")
        require(path not in identities, "group-role-duplicate")
        result = regular_read(path, cap, retain)
        require(mark(info) == mark(regular(path)[1]), "group-role-change")
        identities[path] = mark(info)
        used_ids.add(key)
        return result

    def hold_pin(path, pin, cap, retain=False, binary_id=None, minimum=1):
        path, info = regular(path)
        key = (info.st_dev, info.st_ino)
        require(info.st_nlink == 1 and key not in used_ids and path not in identities, "group-role-alias")
        data, observed = group_read(path, pin, cap, retain, binary_id, minimum)
        require(observed == mark(info), "group-role-change")
        identities[path] = observed
        used_ids.add(key)
        return data

    scope_raw = hold(args.scope, SCOPE_CAP, True)[3]
    inventory_raw = hold(args.inventory, SCOPE_CAP, True)[3]
    producer_raw = hold(args.producer, SCOPE_CAP, True)[3]
    scope = parse_group_scope(scope_raw)
    inventory = verify_group_inventory(scope, inventory_raw)
    producer = verify_group_producer(scope, producer_raw, inventory_raw, inventory)
    for row in scope["source_files"]:
        n, observed, count_lines, _ = hold(source / row["path"], row["bytes"])
        require([n, observed, count_lines] == [row["bytes"], row["sha256"], row["lines"]], "group-source-content")
    # Independently join mapped excluded role identities too. Test bytes are
    # current known physical source; vendor/generated are metadata-only.
    inventory_files = {r["path"]: r for r in inventory["files"]}
    excluded = {
        r["path"]: r["class"]
        for g in producer["groups"]
        for r in g["native_source_partition"]
        if r["class"] != "maintained"
    }
    for name in sorted(excluded):
        row = inventory_files[name]
        if excluded[name] == "test":
            n, observed, count_lines, _ = hold(source / name, row["bytes"])
            require(
                [n, observed, count_lines] == [row["bytes"], row["sha256"], row["lines"]], "group-native-test-content"
            )
        else:
            try:
                path, info = regular(source / name)
            except OSError as exc:
                raise Refusal("group-native-source-shape") from exc
            key = (info.st_dev, info.st_ino)
            require(info.st_nlink == 1 and key not in used_ids and path not in identities, "group-role-alias")
            identities[path] = mark(info)
            used_ids.add(key)
    binaries = {g["binary_path"]: g for g in producer["groups"]}
    for row in scope["objects"]:
        if row["path"] in binaries:
            g = binaries[row["path"]]
            hold_pin(build / row["path"], g["binary_pin4"], OBJECT_CAP, binary_id=g["build_id"])
        else:
            n, observed, _, _ = hold(build / row["path"], row["bytes"])
            require([n, observed] == [row["bytes"], row["sha256"]], "group-object-content")
    raw_paths = set()
    for group in producer["groups"]:
        for raw in group["raw_profiles"]:
            raw_paths.add(work / raw["path"])
            hold_pin(work / raw["path"], raw["pin4"], GROUP_RAW_CAP)
        ref = group["merged_profile"]
        hold_pin(work / ref["path"], ref["pin4"], GROUP_PROFILE_CAP)
    profiles = directory(work / "profiles")
    require(set(profiles.iterdir()) == raw_paths, "group-profile-roster")
    groups_dir = directory(work / "profile-groups")
    expected_dirs = {groups_dir / f"group-{i:03d}" for i in range(len(producer["groups"]))}
    require(
        {p for p in groups_dir.iterdir() if stat.S_ISDIR(p.lstat().st_mode)} == expected_dirs, "group-directory-roster"
    )
    for path in expected_dirs:
        directory(path)

    def read_report(ref, cap, minimum):
        return hold_pin(work / ref["path"], ref["pin4"], cap, True, minimum=minimum)

    contents, receipt = validate_group_reports(scope, producer_raw, inventory_raw, read_report, source)
    require(set(profiles.iterdir()) == raw_paths, "group-profile-roster")
    for path, expected in identities.items():
        require(mark(regular(path)[1]) == expected, "group-role-post")
    for name, previous in (
        ("scope.json", scope_raw),
        ("producer.json", producer_raw),
        ("coverage-inventory.json", inventory_raw),
    ):
        require(regular_read(work / name, SCOPE_CAP, True)[3] == previous, "group-document-post")
    out, evidence = work / "coverage.lcov", work / "coverage.receipt.json"
    require(not os.path.lexists(out) and not os.path.lexists(evidence), "output-exists")
    write_new(evidence, receipt)
    write_new(out, contents)
    result = json.loads(receipt)
    return result["coverage_mode"], len(result["summary_discrepancy_paths"])


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("scope", "source-root", "build-root", "producer", "output", "receipt"):
        parser.add_argument("--" + name, required=True)
    for name in ("empty", "measured", "work-root", "inventory"):
        parser.add_argument("--" + name)
    args = parser.parse_args(argv)
    try:
        direct = (
            args.empty is not None and args.measured is not None and args.work_root is None and args.inventory is None
        )
        grouped = (
            args.empty is None and args.measured is None and args.work_root is not None and args.inventory is not None
        )
        require(direct or grouped, "coverage-route")
        mode, discrepant = run_group(args) if grouped else run(args)
    except Refusal as exc:
        print("FLITZ_NATIVE_COVERAGE HOLD " + str(exc), file=sys.stderr)
        return 2
    except (OSError, ValueError, OverflowError, TypeError, RecursionError):
        print("FLITZ_NATIVE_COVERAGE HOLD io-or-shape", file=sys.stderr)
        return 2
    print(f"FLITZ_NATIVE_COVERAGE PASS report-and-receipt=yes mode={mode} discrepant_files={discrepant} upload=no")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
