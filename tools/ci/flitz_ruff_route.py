"""First-party, source-only planning for the common Ruff development gate.

This module consumes exact Git tree observations and source bodies. It never
invokes Git, Ruff, a shell, a network endpoint, or writes to the filesystem.
No returned command vector authorizes a tool process.
"""

from __future__ import annotations

import hashlib
import io
import json
import re
import tokenize
from dataclasses import dataclass

REPOSITORIES = {"strmt7/FlitzZip": 40, "strmt7/FlitzFS": 40, "strmt7/FlitzRAM": 64}
CONFIG = ".ruff.toml"
LOCK = ".github/requirements/requirements-ruff-linux.txt"
ACTOR = "tools/ci/flitz_ruff_route.py"
TEST = "tools/ci/test_flitz_ruff_route.py"
WORKFLOW = ".github/workflows/flitz-ruff.yml"
CONTROLS = (CONFIG, LOCK, ACTOR, TEST, WORKFLOW)
# Preserve the existing ZIP Windows lint full-source trigger if the shared
# main/scheduled route later qualifies. These are optional policy paths.
LEGACY_WINDOWS_LINT_CONTROLS = (
    ".github/requirements/requirements-lint-windows.in",
    ".github/requirements/requirements-lint-windows.txt",
    ".github/workflows/lint.yml",
    "tools/bootstrap_lint_env.ps1",
    "tools/lint.ps1",
)
BASELINE = (
    ACTOR,
    "tools/ci/flitz_zizmor_scope.py",
    TEST,
    "tools/ci/test_flitz_zizmor_scope.py",
)
CONFIG_BODY = (
    b'line-length = 120\ntarget-version = "py313"\n\n[lint]\n'
    b'select = ["E", "F", "I", "B", "UP", "SIM", "PLW1510"]\n\n'
    b'[format]\nline-ending = "lf"\n'
)
LOCK_BODY = (
    b"ruff==0.17.8 --hash=sha256:c7bd5ecaa7d7546b337e0219be60a935b1bb9ef390fa337c7879b691bc022824\n"
)
MAX_TREE_BYTES = 4 * 1024 * 1024
MAX_TREE_ROLES = 8192
MAX_SOURCE_ROLES = 512
MAX_SOURCE_BYTES = 1024 * 1024
MAX_SOURCE_TOTAL = 16 * 1024 * 1024
MAX_PATH_BYTES = 512
MAX_ARGUMENT_BYTES = 256 * 1024
SOURCE_SUFFIX = (".py", ".pyi")
DIRECTIVE = re.compile(
    r"(?i)(?:\bnoqa\b|\bruff\s*:\s*(?:noqa|ignore|enable|disable|isort|fmt)\b"
    r"|\bisort\s*:\s*(?:skip(?:_file)?|off|on|split)\b|\bfmt\s*:\s*(?:off|on|skip)\b)"
)


@dataclass(frozen=True)
class Role:
    path: str
    mode: str
    kind: str
    native: str
    size: int | None


@dataclass(frozen=True)
class Plan:
    repository: str
    head: str
    tree: str
    selection: str
    reason: str
    roles: tuple[Role, ...]
    current_python_roles: int
    current_python_bytes: int
    selected_bytes: int
    controls: tuple[Role, ...]


def require(condition: bool, message: str) -> None:
    if not condition:
        raise ValueError(message)


def oid(value: str, width: int, *, zero: bool = False) -> bool:
    return (
        type(value) is str
        and len(value) == width
        and re.fullmatch(r"[0-9a-f]+", value) is not None
        and (zero or value != "0" * width)
    )


def native(kind: str, raw: bytes, width: int) -> str:
    require(kind in ("blob", "tree") and type(raw) is bytes and width in (40, 64), "native object")
    framed = kind.encode("ascii") + b" " + str(len(raw)).encode("ascii") + b"\0" + raw
    # Git's SHA-1 object protocol is not a security-integrity algorithm. Keep
    # the independent SHA-256 source digest in every prepared source receipt.
    if width == 40:
        return hashlib.sha1(framed, usedforsecurity=False).hexdigest()
    return hashlib.sha256(framed).hexdigest()


def path_parts(path: str) -> tuple[str, ...]:
    require(type(path) is str, "path type")
    parts = tuple(path.split("/"))
    require(
        len(path.encode("utf-8")) <= MAX_PATH_BYTES
        and len(parts) <= 64
        and all(part not in ("", ".", "..") and part.casefold() != ".git" for part in parts)
        and not any(ord(ch) < 32 or ord(ch) == 127 or ch == "\\" for ch in path),
        "relative exact source path",
    )
    return parts


def python_role(path: str) -> bool:
    parts = path_parts(path)
    if parts[0].casefold() == "third_party":
        require(parts[0] == "third_party", "third party case alias")
        return False
    if not path.casefold().endswith(SOURCE_SUFFIX):
        return False
    require(path.endswith(SOURCE_SUFFIX), "Python extension case alias")
    require(all(re.fullmatch(r"[A-Za-z0-9_.-]+", part) for part in parts), "owned Python path grammar")
    return True


def policy_role(path: str) -> bool:
    parts = path_parts(path)
    if parts[0] == "third_party":
        return False
    # Nested configuration changes also request an all-source scan. The
    # fixed explicit root Ruff configuration is still the only configuration
    # that a planned invocation may use.
    return (
        path in CONTROLS
        or path in LEGACY_WINDOWS_LINT_CONTROLS
        or parts[-1].casefold() in (".ruff.toml", "ruff.toml", "pyproject.toml")
    )


def canonical_tree(roles: tuple[Role, ...], width: int) -> str:
    """Reconstruct exact native trees from complete recursive leaf rows."""
    directories: dict[str, dict[str, tuple[str, str]]] = {"": {}}
    for role in roles:
        parts = path_parts(role.path)
        parent = ""
        for part in parts[:-1]:
            child = part if not parent else parent + "/" + part
            require(part not in directories[parent] or directories[parent][part] == ("40000", child), "tree alias")
            directories[parent][part] = ("40000", child)
            directories.setdefault(child, {})
            parent = child
        require(parts[-1] not in directories[parent], "duplicate tree leaf")
        directories[parent][parts[-1]] = (role.mode, role.native)
    calculated: dict[str, str] = {}
    for parent in sorted(directories, key=lambda x: (x.count("/") + bool(x), x), reverse=True):
        rows = directories[parent]
        encoded = sorted(
            rows,
            key=lambda name: name.encode("utf-8") + (b"/" if rows[name][0] == "40000" else b""),
        )
        pieces = []
        for name in encoded:
            mode, value = rows[name]
            object_id = calculated[value] if mode == "40000" else value
            pieces.append(mode.encode("ascii") + b" " + name.encode("utf-8") + b"\0" + bytes.fromhex(object_id))
        calculated[parent] = native("tree", b"".join(pieces), width)
    return calculated[""]


def parse_tree(raw: bytes, expected: str, width: int) -> tuple[Role, ...]:
    """Parse `git ls-tree -r -l -z --full-tree <commit>`, not a path list."""
    require(type(raw) is bytes and len(raw) <= MAX_TREE_BYTES and oid(expected, width), "tree metadata extent")
    require(raw.endswith(b"\0") and len(raw) > 1, "complete NUL tree")
    parts = raw[:-1].split(b"\0")
    require(0 < len(parts) <= MAX_TREE_ROLES, "tree role cap")
    pattern = re.compile(
        rb"([0-9]{6}) (blob|commit) ([0-9a-f]{" + str(width).encode("ascii") + rb"}) +([0-9]+|-)\t(.+)"
    )
    rows = []
    observed: set[str] = set()
    prefixes: dict[str, str | None] = {}
    selected_prefixes: set[str] = set()
    for part in parts:
        match = pattern.fullmatch(part)
        require(match is not None, "malformed leaf row")
        mode, kind, object_id, extent = (item.decode("ascii") for item in match.groups()[:4])
        path = match.group(5).decode("utf-8", "strict")
        names = path_parts(path)
        require(path not in observed and oid(object_id, width), "duplicate or invalid leaf")
        observed.add(path)
        require(
            (kind == "blob" and mode in ("100644", "100755", "120000") and extent != "-")
            or (kind == "commit" and mode == "160000" and extent == "-"),
            "leaf type and mode",
        )
        if extent != "-":
            require(len(extent) <= 12 and (extent == "0" or not extent.startswith("0")), "canonical extent")
        size = None if extent == "-" else int(extent)
        selected = python_role(path) or policy_role(path)
        for i in range(1, len(names) + 1):
            prefix = "/".join(names[:i])
            folded = prefix.casefold()
            if folded in prefixes and prefixes[folded] != prefix:
                prefixes[folded] = None
            else:
                prefixes[folded] = prefix
            if selected:
                selected_prefixes.add(folded)
        rows.append(Role(path, mode, kind, object_id, size))
    require(all(prefixes[prefix] is not None for prefix in selected_prefixes), "selected case alias")
    result = tuple(sorted(rows, key=lambda row: row.path))
    require(canonical_tree(result, width) == expected, "native tree mismatch")
    return result


def python_rows(rows: tuple[Role, ...]) -> tuple[Role, ...]:
    python = tuple(row for row in rows if python_role(row.path))
    require(0 < len(python) <= MAX_SOURCE_ROLES, "Python roster cap")
    require(
        all(row.mode == "100644" and row.kind == "blob" and row.size is not None and 0 <= row.size <= MAX_SOURCE_BYTES
            for row in python),
        "owned Python extent or mode",
    )
    require(sum(row.size for row in python) <= MAX_SOURCE_TOTAL, "Python body total cap")
    return python


def control_rows(rows: tuple[Role, ...]) -> tuple[Role, ...]:
    by_path = {row.path: row for row in rows}
    require(all(name in by_path for name in CONTROLS), "missing route control")
    controls = tuple(by_path[name] for name in CONTROLS)
    require(
        all(row.mode == "100644" and row.kind == "blob" and row.size is not None and 0 < row.size <= MAX_SOURCE_BYTES
            for row in controls),
        "control extent or mode",
    )
    return controls


def route(
    repository: str,
    event: str,
    ref: str,
    head: str,
    tree: str,
    current_raw: bytes,
    *,
    manual: str = "",
    before: str = "",
    forced: bool = False,
    ancestry: str = "UNAVAILABLE",
    prior_tree: str = "",
    prior_raw: bytes | None = None,
) -> Plan:
    """Use a verified previous tree only for a normal ancestor main push.

    The transport must establish the exact repository, commit/tree identities,
    and ancestry separately. Invalid supplied previous-tree data is a refusal,
    not a convenient way to claim a no-change result.
    """
    require(type(repository) is str and repository in REPOSITORIES and ref == "refs/heads/main", "repository or ref")
    width = REPOSITORIES[repository]
    require(oid(head, width) and type(forced) is bool, "head or forced")
    current = parse_tree(current_raw, tree, width)
    python = python_rows(current)
    controls = control_rows(current)
    roster = {row.path: row for row in python}
    selection = "ALL"
    reason = "SCHEDULE"
    selected = python
    if event == "workflow_dispatch":
        require(manual in ("baseline", "all") and before == "" and not forced and ancestry == "UNAVAILABLE"
                and prior_tree == "" and prior_raw is None, "manual inputs")
        if manual == "baseline":
            require(all(name in roster for name in BASELINE), "missing fixed baseline")
            selection, reason = "BASELINE", "MANUAL_BASELINE"
            selected = tuple(roster[name] for name in sorted(BASELINE))
        else:
            reason = "MANUAL_ALL"
    elif event == "schedule":
        require(manual == before == prior_tree == "" and not forced and ancestry == "UNAVAILABLE"
                and prior_raw is None, "schedule inputs")
    elif event == "push":
        require(manual == "" and ancestry in ("YES", "NO", "UNAVAILABLE"), "push inputs")
        require(before == "" or oid(before, width, zero=True), "before object identity")
        require(before != head, "same before and head")
        previous_present = prior_raw is not None or prior_tree != ""
        if forced or before in ("", "0" * width) or ancestry != "YES":
            require(not previous_present, "unadmitted previous tree")
            reason = "FORCED" if forced else "MISSING_BEFORE" if before in ("", "0" * width) else "ANCESTRY_UNAVAILABLE"
        else:
            require(type(prior_raw) is bytes and oid(prior_tree, width), "verified prior tree required")
            old = {row.path: row for row in parse_tree(prior_raw, prior_tree, width)}
            new = {row.path: row for row in current}
            changed = {path for path in old.keys() | new.keys() if old.get(path) != new.get(path)}
            if any(policy_role(path) for path in changed):
                reason = "POLICY_CHANGED"
            elif any(python_role(path) and path not in roster for path in changed):
                reason = "PYTHON_REMOVED"
            else:
                selected = tuple(roster[path] for path in sorted(changed & roster.keys()))
                selection = "CHANGED" if selected else "NONE"
                reason = "PYTHON_CHANGED" if selected else "NO_CURRENT_PYTHON_CHANGES"
    else:
        raise ValueError("unadmitted event")
    return Plan(repository, head, tree, selection, reason, selected, len(python),
                sum(row.size for row in python), sum(row.size for row in selected), controls)


def directives(raw: bytes) -> tuple[str, int]:
    """Count potential existing suppression comments without emitting source."""
    count = 0
    try:
        for token in tokenize.tokenize(io.BytesIO(raw).readline):
            if token.type == tokenize.COMMENT and DIRECTIVE.search(token.string):
                count += 1
    except (SyntaxError, UnicodeError, tokenize.TokenError, LookupError):
        return "TOKENIZATION_UNASSESSED", count
    return ("PRESENT" if count else "NONE_OBSERVED"), count


def prepare(plan: Plan, bodies: dict[str, bytes]) -> dict[str, object]:
    """Bind all exact selected bodies, not a filesystem or supplier process."""
    require(type(plan) is Plan and type(plan.repository) is str and plan.repository in REPOSITORIES, "plan type")
    width = REPOSITORIES[plan.repository]
    require(
        oid(plan.head, width) and oid(plan.tree, width) and plan.selection in ("ALL", "BASELINE", "CHANGED", "NONE"),
        "plan identity",
    )
    require(type(plan.roles) is tuple and type(plan.controls) is tuple and type(bodies) is dict, "plan roster type")
    require(
        all(type(row) is Role and type(row.size) is int and 0 <= row.size <= MAX_SOURCE_BYTES
            and row.mode == "100644" and row.kind == "blob" and oid(row.native, width)
            for row in plan.controls + plan.roles),
        "material role type",
    )
    require(tuple(row.path for row in plan.controls) == CONTROLS, "control roster")
    # The caller must independently repeat route() on the same captured tree
    # inputs and compare the entire immutable plan. This pure routine does
    # not attest the origin of a supplied Plan.
    need_paths = {row.path for row in plan.roles} | set(CONTROLS)
    require(set(bodies) == need_paths and len(plan.roles) <= MAX_SOURCE_ROLES, "selected body roster")
    require(
        tuple(row.path for row in plan.roles) == tuple(sorted({row.path for row in plan.roles}))
        and all(python_role(row.path) for row in plan.roles)
        and (plan.selection == "NONE") == (not plan.roles),
        "selected role shape",
    )
    require(
        sum(row.size for row in plan.roles) == plan.selected_bytes <= MAX_SOURCE_TOTAL
        and plan.current_python_roles >= len(plan.roles) and plan.current_python_bytes >= plan.selected_bytes,
        "plan conservation",
    )
    require(
        (plan.selection != "ALL" or (len(plan.roles), plan.selected_bytes) ==
         (plan.current_python_roles, plan.current_python_bytes))
        and (plan.selection != "BASELINE" or tuple(row.path for row in plan.roles) == tuple(sorted(BASELINE)))
        and 0 < plan.current_python_roles <= MAX_SOURCE_ROLES
        and 0 <= plan.current_python_bytes <= MAX_SOURCE_TOTAL,
        "route selection conservation",
    )
    require(bodies[CONFIG] == CONFIG_BODY and bodies[LOCK] == LOCK_BODY, "fixed configuration or lock")
    pins = {}
    for row in plan.controls + plan.roles:
        raw = bodies[row.path]
        require(
            type(raw) is bytes and row.mode == "100644" and row.kind == "blob"
            and len(raw) == row.size <= MAX_SOURCE_BYTES and native("blob", raw, width) == row.native,
            "body does not match exact native leaf",
        )
        item = (len(raw), hashlib.sha256(raw).hexdigest(), row.native)
        require(row.path not in pins or pins[row.path] == item, "control alias")
        pins[row.path] = item
    args = tuple("./" + row.path for row in plan.roles)
    require(sum(len(arg.encode("utf-8")) + 1 for arg in args) <= MAX_ARGUMENT_BYTES, "argument cap")
    common = ("--config", "./" + CONFIG, "--no-cache", "--no-respect-gitignore", "--no-force-exclude")
    commands: tuple[tuple[str, ...], ...] = ()
    if args:
        commands = (
            ("check", *common, "--no-fix", "--show-files", "--", *args),
            ("check", *common, "--no-fix", "--output-format", "concise", "--", *args),
            ("format", *common, "--check", "--output-format", "concise", "--", *args),
        )
    census = {row.path: directives(bodies[row.path]) for row in plan.roles}
    manifest = json.dumps(pins, sort_keys=True, separators=(",", ":"), ensure_ascii=True).encode("ascii")
    return {
        "selection": plan.selection,
        "reason": plan.reason,
        "selected": tuple(row.path for row in plan.roles),
        "selected_bytes": plan.selected_bytes,
        "source_sha256": hashlib.sha256(manifest).hexdigest(),
        "pins": pins,
        "directives": census,
        "arguments": commands,
        "supplier": "UNASSESSED",
        "execution": "NOT_RUN",
        "repository_coverage": "UNASSESSED",
    }
