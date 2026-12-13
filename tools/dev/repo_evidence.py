"""Route exact repository receipts and expose bounded JSON Pointer views."""

from __future__ import annotations

from dataclasses import dataclass
import json
from pathlib import PurePosixPath
import re

PAGE_ITEMS = 32
OUTPUT_LINES = 120
OUTPUT_BYTES = 12 * 1024
SCALAR_BYTES = 160
COMMIT_PREFIX = re.compile(r"[a-f0-9]{7,40}")


@dataclass(frozen=True)
class EvidenceLocation:
    """A maintained receipt path or a receipt bound to an exact Git commit."""

    path: str
    revision: str | None = None


def checked_path(path, *, json_only=False):
    """Validate a relative evidence path; optionally require a JSON receipt."""
    relative = PurePosixPath(path)
    if (not path.startswith("docs/evidence/") or any(c in path for c in ("\\", ":")) or
            any(ord(c) < 32 or ord(c) == 127 for c in path) or
            any(part in ("", ".", "..") for part in path.split("/")) or
            (json_only and relative.suffix != ".json")):
        raise ValueError("Expected a repository evidence path" + (" ending in .json" if json_only else ""))
    return relative.as_posix()


def commit_receipts(query, git):
    """Return exact commit and sorted added/modified JSON receipt paths."""
    if not COMMIT_PREFIX.fullmatch(query):
        raise ValueError("Use a commit prefix of at least seven hexadecimal characters")
    revision = git("rev-parse", "--verify", f"{query}^{{commit}}").decode("ascii").strip()
    if not re.fullmatch(r"[a-f0-9]{40}", revision):
        raise ValueError("Git did not resolve an exact commit")
    # Read the actual commit header. A shallow boundary must not masquerade
    # as a root commit and report every existing receipt as newly added.
    header = git("cat-file", "-p", revision).split(b"\n\n", 1)[0]
    parents = [line[7:].decode("ascii") for line in header.splitlines() if line.startswith(b"parent ")]
    if any(not re.fullmatch(r"[a-f0-9]{40}", parent) for parent in parents):
        raise ValueError("Git did not resolve the commit's parents")
    trees = (parents[0], revision) if parents else ("--root", revision)
    changes = git("diff-tree", "--no-commit-id", "--name-only", "-r", "-z",
                  "--diff-filter=AM", "--no-renames", *trees, "--", "docs/evidence")
    paths = {checked_path(raw.decode("utf-8"), json_only=True) for raw in changes.split(b"\0")
             if raw and raw.endswith(b".json")}
    return revision, sorted(paths)


def locate(state, query, git):
    """Prefer maintained state/history receipts; otherwise bind the commit diff."""
    value = state.get(query)
    if isinstance(value, dict):
        value = value.get("evidence")
    if isinstance(value, str) and value.startswith("docs/evidence/"):
        return EvidenceLocation(checked_path(value))
    prefix, separator, requested = query.partition(":")
    if separator:
        path = checked_path(requested, json_only=True)
        revision, paths = commit_receipts(prefix, git)
        if path not in paths:
            raise ValueError("Receipt was not added or modified by the exact commit")
        return EvidenceLocation(path, revision)
    if not COMMIT_PREFIX.fullmatch(query):
        raise ValueError("Use a state key or a commit prefix of at least seven characters")
    history = state.get("cloud_cpu_continuation", {}).get("evidence_by_commit", {})
    matches = [path for commit, path in history.items() if commit.startswith(query)]
    if len(matches) > 1:
        raise ValueError("Commit prefix must identify one continuation receipt")
    if matches:
        return EvidenceLocation(checked_path(matches[0]))
    revision, paths = commit_receipts(query, git)
    if len(paths) != 1:
        raise ValueError(f"Commit changes {len(paths)} JSON receipts; use --evidence-paths {query}, then COMMIT:PATH")
    return EvidenceLocation(paths[0], revision)


def unique_object(pairs):
    """Reject duplicate JSON keys rather than silently selecting one value."""
    result = {}
    for key, value in pairs:
        if key in result:
            raise ValueError("Evidence has a duplicate JSON key")
        result[key] = value
    return result


def reject_constant(value):
    """Refuse non-JSON numeric constants rather than normalize them."""
    raise ValueError(f"Invalid JSON constant: {value}")


def load_receipt(location, root, git):
    """Read a maintained path or exact committed blob as strict JSON."""
    path = checked_path(location.path, json_only=True)
    if location.revision:
        raw = git("show", f"{location.revision}:{path}")
    else:
        candidate = (root / path).resolve()
        if not candidate.is_relative_to(root.resolve() / "docs/evidence"):
            raise ValueError("Maintained receipt resolves outside the evidence directory")
        raw = candidate.read_bytes()
    return json.loads(raw, object_pairs_hook=unique_object, parse_constant=reject_constant)


def pointer_value(value, pointer):
    """Resolve an RFC 6901 JSON Pointer with canonical array indexes."""
    if pointer == "":
        return value
    if not pointer.startswith("/"):
        raise ValueError("JSON Pointer must be empty or start with /")
    for raw in pointer[1:].split("/"):
        if re.search(r"~(?:[^01]|$)", raw):
            raise ValueError("Invalid JSON Pointer escape")
        token = raw.replace("~1", "/").replace("~0", "~")
        if isinstance(value, dict):
            if token not in value:
                raise ValueError(f"JSON Pointer key not found: {token}")
            value = value[token]
        elif isinstance(value, list):
            if not re.fullmatch(r"0|[1-9][0-9]*", token):
                raise ValueError("JSON Pointer array index must be canonical")
            index = int(token)
            if index >= len(value):
                raise ValueError("JSON Pointer array index is out of range")
            value = value[index]
        else:
            raise ValueError("JSON Pointer cannot descend into a scalar")
    return value


def pointer_child(pointer, key):
    """Encode one literal object key or array index as a child pointer."""
    return pointer + "/" + str(key).replace("~", "~0").replace("/", "~1")


def describe(value):
    """Return a compact type, count, or complete small scalar representation."""
    if isinstance(value, dict):
        return f"object ({len(value)} keys)"
    if isinstance(value, list):
        return f"array ({len(value)} items)"
    text = json.dumps(value, ensure_ascii=False)
    if len(text.encode("utf-8")) <= SCALAR_BYTES:
        return text
    return f"string ({len(value)} characters)" if isinstance(value, str) else "scalar (inspect exact value)"


def _fits_budget(text):
    """Count the full serialized view, including line breaks and any continuation."""
    return len(text.encode("utf-8")) <= OUTPUT_BYTES and len(text.splitlines()) <= OUTPUT_LINES


def bounded(text):
    """Return an entire output only when it fits the navigation budget."""
    if not _fits_budget(text):
        raise ValueError("Evidence output exceeds the 120-line/12-KiB budget; use --evidence-index or source ranges")
    return text


def render_index(location, value, pointer, offset=0):
    """Return the largest complete prefix of at most PAGE_ITEMS direct children."""
    selected = pointer_value(value, pointer)
    provenance = location.revision or "maintained working-tree receipt"
    lines = [f"{location.path} | {provenance}",
             f"Pointer {json.dumps(pointer, ensure_ascii=False)} | {describe(selected)}"]
    keys = sorted(selected) if isinstance(selected, dict) else range(len(selected)) if isinstance(selected, list) else ()
    if not 0 <= offset <= len(keys):
        raise ValueError("Evidence index offset is out of range")
    if offset == len(keys):
        return bounded("\n".join(lines) + "\n")

    stop = offset
    for key in keys[offset:offset + PAGE_ITEMS]:
        child = json.dumps(pointer_child(pointer, key), ensure_ascii=False)
        if len(child) > OUTPUT_BYTES:  # Even a single-byte encoding cannot fit.
            break
        lines.append(f"{child}\t{describe(selected[key])}")
        stop += 1
    # Try the full page first: its last child can cost less than a continuation.
    while stop > offset:
        page = "\n".join(lines) + "\n"
        if stop < len(keys):
            page += f"Next page: --offset {stop} ({len(keys) - stop} remaining)\n"
        if _fits_budget(page):
            return page
        lines.pop()
        stop -= 1
    raise ValueError("Evidence index budget cannot fit one child; use a narrower pointer or source ranges")


def render_value(value, pointer):
    """Emit the complete selected JSON value, or refuse before any output."""
    return bounded(json.dumps(pointer_value(value, pointer), ensure_ascii=False, indent=2) + "\n")
