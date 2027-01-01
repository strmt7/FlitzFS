"""Reject oversized GitHub Actions workflow objects before a hosted run can disappear.

The input is an exact Git HEAD tree listing from `git ls-tree -r -l -z`.
This guard covers the documented workflow-file byte limit, not YAML syntax.
The optional FS calibration check is a conservative source expansion budget
for one closed anchor form; it is not GitHub's undocumented parser object limit.
"""

from __future__ import annotations

import re
import sys
from dataclasses import dataclass

MAX_WORKFLOW_BYTES = 500_000
MAX_TREE_WIRE = 1_048_576
MAX_TRACKED_WORKFLOWS = 512
FS_CALIBRATION_EXPANSION_BYTES = 4_500_000
WORKFLOW_PATH = re.compile(rb"\.github/workflows/[A-Za-z0-9._-]+\.ya?ml\Z")
OID = re.compile(rb"[0-9a-f]{40}\Z")
SIZE = re.compile(rb"(?:0|[1-9][0-9]{0,15})\Z")


class Hold(ValueError):
    pass


@dataclass(frozen=True)
class Workflow:
    path: str
    native: str
    size: int


def require(condition: bool, code: str) -> None:
    if not condition:
        raise Hold(code)


def parse_tree(wire: bytes) -> list[Workflow]:
    require(type(wire) is bytes and 0 < len(wire) <= MAX_TREE_WIRE and wire.endswith(b"\0"), "TREE_WIRE")
    count = wire.count(b"\0")
    require(0 < count <= MAX_TRACKED_WORKFLOWS, "TREE_COUNT")
    paths: set[bytes] = set()
    workflows: list[Workflow] = []
    for row in wire[:-1].split(b"\0"):
        require(row.count(b"\t") == 1, "TREE_ROW")
        meta, path = row.split(b"\t", 1)
        require(0 < len(path) <= 1024 and path.startswith(b".github/workflows/"), "TREE_PATH")
        require(path not in paths, "DUPLICATE_PATH")
        paths.add(path)
        # GitHub consumes only YAML workflow files. A nested or aliased YAML
        # path is refused instead of being silently dropped.
        if not path.lower().endswith((b".yml", b".yaml")):
            continue
        require(WORKFLOW_PATH.fullmatch(path) is not None, "WORKFLOW_PATH")
        fields = meta.split()
        require(len(fields) == 4, "TREE_FIELDS")
        mode, kind, oid, size = fields
        require(mode in (b"100644", b"100755") and kind == b"blob", "WORKFLOW_ROLE")
        require(OID.fullmatch(oid) is not None and SIZE.fullmatch(size) is not None, "TREE_ID_SIZE")
        workflows.append(Workflow(path.decode("ascii"), oid.decode("ascii"), int(size)))
    require(bool(workflows), "NO_WORKFLOWS")
    require(len({x.path.casefold() for x in workflows}) == len(workflows), "WORKFLOW_CASE_ALIAS")
    return sorted(workflows, key=lambda x: x.path)


def violations(workflows: list[Workflow]) -> list[Workflow]:
    return [x for x in workflows if x.size > MAX_WORKFLOW_BYTES]


def fs_calibration_expansion(raw: bytes) -> tuple[int, int, int]:
    """Closed lexical measurement of the exact FS calibration steps anchor.

    Counts source bytes plus each repeated anchor's raw source body, without
    pretending to emulate the provider's YAML implementation or heap accounting.
    Only reviewed block scalar forms and one exact structural anchor/alias
    grammar are admitted; additional YAML features can cause a conservative HOLD.
    """
    require(type(raw) is bytes and 0 < len(raw) <= MAX_WORKFLOW_BYTES, "FS_EXPANSION_WIRE")
    require(raw.isascii() and b"\r" not in raw and b"\t" not in raw and raw.endswith(b"\n"),
            "FS_EXPANSION_LINE")
    anchor = b"    steps: &calibration_steps\n"
    alias = b"    steps: *calibration_steps\n"
    boundary = b"  manual-configuration:\n"
    scalar_header = re.compile(rb"( *)(if|run|sparse-checkout): ([|>][+-]?)\n")
    scalar_forms = {(b"if", b">-"), (b"run", b"|"), (b"sparse-checkout", b"|")}
    token = re.compile(rb"(^|[ :\[\]{},])([&*][^ \n,\[\]{}]+)")
    anchors, aliases, boundaries = [], [], []
    scalar_indent = None
    position = 0
    for line in raw.splitlines(keepends=True):
        offset = position
        position += len(line)
        if not line.strip():
            continue
        indentation = len(line) - len(line.lstrip(b" "))
        if scalar_indent is not None and indentation > scalar_indent:
            continue
        scalar_indent = None
        if line.lstrip().startswith(b"#"):
            continue
        header = scalar_header.fullmatch(line)
        if header is not None:
            require((header[2], header[3]) in scalar_forms, "FS_EXPANSION_SCALAR")
            scalar_indent = indentation
            continue
        require(re.search(rb":[ ]+[|>]", line) is None, "FS_EXPANSION_SCALAR")
        if line == anchor:
            anchors.append(offset + len(line))
            continue
        if line == alias:
            aliases.append(offset)
            continue
        if line == boundary:
            boundaries.append(offset)
        # Exact reviewed GitHub expression values contain infix logical &&.
        # Those are plain values, not YAML anchor properties. No operator
        # exception at the start of a value or inside flow collection syntax.
        plain = line.lstrip()
        match_value = re.match(rb"^[A-Za-z0-9_-]+: (.+)\n$", plain)
        expression = bool(match_value and (
            match_value[1].startswith(b"$" + b"{{ ") and match_value[1].endswith(b" }}") or
            plain.startswith(b"if: ") and re.match(rb"[A-Za-z0-9_(]", match_value[1])))
        for match in token.finditer(line):
            operator = (expression and match[1] == b" " and match[2] == b"&&" and
                        match.end() < len(line) and line[match.end():match.end() + 1] == b" " and
                        match.start(2) > line.index(b":") + 2)
            require(operator, "FS_EXPANSION_ALIAS")
    require(position == len(raw) and len(anchors) == len(boundaries) == 1, "FS_EXPANSION_ANCHOR")
    begin, end = anchors[0], boundaries[0]
    count = len(aliases)
    require(end > begin and 0 < count <= 128, "FS_EXPANSION_ROSTER")
    require(all(line == b"\n" or line.startswith(b" " * 6)
                for line in raw[begin:end].splitlines(keepends=True)), "FS_EXPANSION_BLOCK")
    require(all(offset >= end for offset in aliases), "FS_EXPANSION_ORDER")
    total = len(raw) + (end - begin) * count
    return (end - begin, count, total)


def check_fs_expansion() -> int:
    try:
        block, aliases, estimated = fs_calibration_expansion(sys.stdin.buffer.read(MAX_WORKFLOW_BYTES + 1))
    except Hold as exc:
        print("FLITZ_WORKFLOW_FS_EXPANSION_HOLD " + str(exc), file=sys.stderr)
        return 78
    print(f"FLITZ_WORKFLOW_FS_EXPANSION anchor_body_bytes={block} aliases={aliases} "
          f"estimated_source_bytes={estimated} engineering_limit={FS_CALIBRATION_EXPANSION_BYTES}")
    return 78 if estimated > FS_CALIBRATION_EXPANSION_BYTES else 0


def main() -> int:
    if sys.argv[1:] == ["--fs-calibration-expansion"]:
        return check_fs_expansion()
    if len(sys.argv) != 1:
        print("FLITZ_WORKFLOW_LIMIT_HOLD ARGS", file=sys.stderr)
        return 78
    try:
        # The producer's broken pipe remains a workflow failure via pipefail.
        wire = sys.stdin.buffer.read(MAX_TREE_WIRE + 1)
        workflows = parse_tree(wire)
    except Hold as exc:
        print("FLITZ_WORKFLOW_LIMIT_HOLD " + str(exc), file=sys.stderr)
        return 78
    failures = violations(workflows)
    for row in failures:
        print(f"FLITZ_WORKFLOW_LIMIT_EXCEEDED {row.path} {row.size} limit={MAX_WORKFLOW_BYTES}", file=sys.stderr)
    maximum = max(x.size for x in workflows)
    print(f"FLITZ_WORKFLOW_LIMIT files={len(workflows)} max_bytes={maximum} oversized={len(failures)}")
    return 78 if failures else 0


if __name__ == "__main__":
    raise SystemExit(main())
