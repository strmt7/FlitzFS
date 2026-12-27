"""Closed pure consistency relation for authored embedded-source workflows.

This is not a YAML evaluator, shell parser, source authority or workflow runner.
An independently reviewed exact role/site plan must enumerate every relevant
embedded source and digest site. Unknown syntax or missing roles hold.
"""

from __future__ import annotations

import base64
import binascii
import hashlib
import re
import zlib
from dataclasses import dataclass
from enum import StrEnum

MAX_ROOT = 2 * 1024 * 1024
MAX_ROLE = 16 * 1024 * 1024
MAX_TOTAL = 64 * 1024 * 1024
MAX_ROLES = 128
MAX_SITES = 512
MAX_MARKERS = 128
MAX_LINES = 65536
NAME = re.compile(r"[A-Z][A-Z0-9_]{0,63}")
SHA = re.compile(r"[0-9a-f]{64}")
LITERAL = re.compile(rb"( *)([A-Za-z0-9_.-]{1,128}): (\|(?:[1-9][-+]?|[-+][1-9]?)?)")
HERE_TOKEN = re.compile(rb"[A-Za-z_][A-Za-z0-9_]{0,63}")


class Refusal(ValueError):
    """Finite policy refusal; never include workflow or actor bytes."""


def need(ok: bool, code: str) -> None:
    if not ok:
        raise Refusal(code)


# StrEnum retains string value equality/JSON and exact member type; str(member) returns the value.
class Kind(StrEnum):
    ROOT = "ROOT"
    EXTERNAL = "EXTERNAL"
    YAML_LITERAL = "YAML_LITERAL"
    HEREDOC = "HEREDOC"
    BASE64 = "BASE64"
    GZIP = "GZIP"
    CONCAT = "CONCAT"
    CRLF = "CRLF"


class SiteKind(StrEnum):
    PAIR = "PAIR"
    SHA256 = "SHA256"
    EXTENT = "EXTENT"


@dataclass(frozen=True)
class Role:
    name: str
    kind: Kind
    bytes: int
    sha256: str
    parent: str = ""
    marker: bytes = b""
    marker_count: int = 0
    occurrence: int = 0
    content_indent: int = 0
    terminator: bytes = b""
    base64_width: int = 0
    forbid_expression: bool = True
    parents: tuple[str, ...] = ()


@dataclass(frozen=True)
class Site:
    parent: str
    target: str
    kind: SiteKind
    prefix: bytes
    suffix: bytes
    separator: bytes = b""
    count: int = 1


@dataclass(frozen=True)
class PairTuple:
    """One exact bounded tuple of ordered extent/digest pairs."""

    parent: str
    targets: tuple[str, ...]
    prefix: bytes
    suffix: bytes
    pair_separator: bytes
    between: bytes
    count: int = 1


@dataclass(frozen=True)
class RootAnchor:
    """Explicit externally pinned root-run literal structural site."""

    parent: str
    target: str
    root_sha256: str
    target_bytes: int
    target_sha256: str
    marker: bytes
    occurrence: int


@dataclass(frozen=True)
class Receipt:
    status: str
    roles: int
    sites: int
    bytes: int
    actual_authority: str
    embedded_sites: int = 0
    structural_sites: int = 0


def name(value: str) -> None:
    need(type(value) is str and NAME.fullmatch(value), "ROLE_NAME")


def check_lf_text(raw: bytes) -> None:
    need(type(raw) is bytes and 0 < len(raw) <= MAX_ROLE and raw.endswith(b"\n"), "TEXT_EXTENT")
    need(b"\r" not in raw and b"\0" not in raw, "TEXT_CANONICAL")
    need(raw.count(b"\n") <= MAX_LINES, "TEXT_LINES")
    try:
        raw.decode("utf-8", "strict")
    except UnicodeError:
        raise Refusal("TEXT_CANONICAL") from None


def text_lines(raw: bytes) -> list[bytes]:
    check_lf_text(raw)
    return raw[:-1].split(b"\n")


def check_role(spec: Role) -> None:
    need(type(spec) is Role and type(spec.kind) is Kind, "ROLE_SHAPE")
    name(spec.name)
    need(
        type(spec.bytes) is int
        and 0 < spec.bytes <= MAX_ROLE
        and type(spec.sha256) is str
        and SHA.fullmatch(spec.sha256)
        and type(spec.parent) is str
        and type(spec.marker) is bytes
        and type(spec.marker_count) is int
        and type(spec.occurrence) is int
        and type(spec.content_indent) is int
        and type(spec.terminator) is bytes
        and type(spec.base64_width) is int
        and type(spec.forbid_expression) is bool
        and type(spec.parents) is tuple,
        "ROLE_SHAPE",
    )
    if spec.kind is Kind.CONCAT:
        need(
            spec.parent == ""
            and spec.marker == spec.terminator == b""
            and spec.marker_count == spec.occurrence == spec.content_indent == spec.base64_width == 0
            and 2 <= len(spec.parents) <= 8,
            "CONCAT_SHAPE",
        )
        for parent in spec.parents:
            name(parent)
            need(parent != spec.name, "ROLE_PARENT")
        need(len(set(spec.parents)) == len(spec.parents), "CONCAT_SHAPE")
        return
    need(spec.parents == (), "ROLE_SHAPE")
    if spec.kind in {Kind.ROOT, Kind.EXTERNAL}:
        need(
            spec.parent == ""
            and spec.marker == spec.terminator == b""
            and spec.marker_count == spec.occurrence == spec.content_indent == spec.base64_width == 0,
            "ROLE_SHAPE",
        )
        if spec.kind is Kind.ROOT:
            need(spec.bytes <= MAX_ROOT, "ROOT_EXTENT")
        return
    name(spec.parent)
    need(spec.parent != spec.name, "ROLE_PARENT")
    if spec.kind in {Kind.YAML_LITERAL, Kind.HEREDOC}:
        need(
            0 < len(spec.marker) <= 512
            and b"\n" not in spec.marker
            and b"\r" not in spec.marker
            and 1 <= spec.occurrence <= spec.marker_count <= MAX_MARKERS
            and spec.base64_width == 0,
            "MARKER",
        )
        if spec.kind is Kind.YAML_LITERAL:
            need(1 <= spec.content_indent <= 64 and spec.terminator == b"", "LITERAL_INDENT")
        else:
            need(spec.content_indent == 0 and HERE_TOKEN.fullmatch(spec.terminator), "HEREDOC")
    else:
        need(
            spec.marker == spec.terminator == b"" and spec.marker_count == spec.occurrence == spec.content_indent == 0,
            "ROLE_SHAPE",
        )
        if spec.kind is Kind.BASE64:
            need(spec.base64_width == 0 or 4 <= spec.base64_width <= 128 and spec.base64_width % 4 == 0, "BASE64_WIDTH")
        else:
            need(spec.base64_width == 0, "ROLE_SHAPE")


def marker_index(lines: list[bytes], spec: Role) -> int:
    positions = []
    for i, line in enumerate(lines):
        if line == spec.marker:
            need(len(positions) < spec.marker_count, "MARKER_ROSTER")
            positions.append(i)
    need(len(positions) == spec.marker_count, "MARKER_ROSTER")
    return positions[spec.occurrence - 1]


def yaml_literal(raw: bytes, spec: Role) -> bytes:
    """Canonical implicit or explicit literal only; no folded/alias/scalar evaluation."""
    need(spec.kind is Kind.YAML_LITERAL, "LITERAL_KIND")
    lines = text_lines(raw)
    match = LITERAL.fullmatch(spec.marker)
    need(match is not None, "LITERAL_MARKER")
    indent = spec.content_indent
    style = match[3][1:]
    digits = [value for value in style if 49 <= value <= 57]
    explicit = bool(digits)
    if explicit:
        need(len(digits) == 1 and indent == len(match[1]) + digits[0] - 48, "LITERAL_INDENT")
    else:
        need(indent > len(match[1]), "LITERAL_INDENT")
    selected = []
    first = True
    for line in lines[marker_index(lines, spec) + 1 :]:
        if line == b"":
            selected.append(b"")
            continue
        need(line.strip(b" \t") != b"", "LITERAL_BLANK")
        actual = len(line) - len(line.lstrip(b" "))
        if actual < indent:
            need(actual <= len(match[1]) and line[actual : actual + 1] != b"\t", "LITERAL_INDENT")
            break
        if first:
            need(explicit or actual == indent, "LITERAL_IMPLICIT_INDENT")
            first = False
        selected.append(line[indent:])
    need(not first, "LITERAL_EMPTY")
    body = b"\n".join(selected) + b"\n"
    if b"+" in style:
        return body
    if b"-" in style:
        return body.rstrip(b"\n")
    return body.rstrip(b"\n") + b"\n"


def heredoc(raw: bytes, spec: Role) -> bytes:
    """One exact quoted, non-tab-stripping delimiter; body is literal LF bytes."""
    need(spec.kind is Kind.HEREDOC, "HEREDOC")
    lines = text_lines(raw)
    start = marker_index(lines, spec)
    token = b"<<'" + spec.terminator + b"'"
    need(spec.marker.count(b"<<") == 1 and spec.marker.count(token) == 1, "HEREDOC_MARKER")
    positions = []
    for i, line in enumerate(lines):
        if line == spec.terminator:
            need(not positions, "HEREDOC_TERM")
            positions.append(i)
    need(len(positions) == 1 and positions[0] > start + 1, "HEREDOC_TERM")
    return b"\n".join(lines[start + 1 : positions[0]]) + b"\n"


def decode_base64(raw: bytes, spec: Role) -> bytes:
    need(spec.kind is Kind.BASE64, "BASE64_KIND")
    width = spec.base64_width
    if width:
        need(raw.endswith(b"\n"), "BASE64_CANONICAL")
        need(raw.count(b"\n") <= MAX_LINES, "BASE64_LINES")
        lines = raw[:-1].split(b"\n")
        need(
            bool(lines) and all(len(line) == width for line in lines[:-1]) and 1 <= len(lines[-1]) <= width,
            "BASE64_CANONICAL",
        )
        joined = b"".join(lines)
    else:
        joined = raw
    need(0 < len(joined) <= 4 * ((spec.bytes + 2) // 3), "BASE64_EXTENT")
    try:
        decoded = base64.b64decode(joined, validate=True)
    except (binascii.Error, ValueError):
        raise Refusal("BASE64_CANONICAL") from None
    need(base64.b64encode(decoded) == joined, "BASE64_CANONICAL")
    return decoded


def decode_gzip(raw: bytes, spec: Role) -> bytes:
    need(spec.kind is Kind.GZIP, "GZIP_KIND")
    try:
        reader = zlib.decompressobj(wbits=31)
        data = reader.decompress(raw, spec.bytes + 1)
        need(
            len(data) == spec.bytes and reader.eof and reader.unused_data == reader.unconsumed_tail == b"",
            "GZIP_EXTENT_OR_TAIL",
        )
        need(reader.flush(1) == b"", "GZIP_EXTENT_OR_TAIL")
    except zlib.error:
        raise Refusal("GZIP_SHAPE") from None
    return data


def concat_roles(prior: dict[str, bytes], spec: Role) -> bytes:
    need(spec.kind is Kind.CONCAT and all(parent in prior for parent in spec.parents), "ROLE_PARENT")
    chunks = tuple(prior[parent] for parent in spec.parents)
    need(sum(map(len, chunks)) == spec.bytes, "CONCAT_EXTENT")
    need(sum(chunk.count(b"\n") for chunk in chunks) <= MAX_LINES, "TEXT_LINES")
    for chunk in chunks:
        check_lf_text(chunk)
    return b"".join(chunks)


def crlf_role(raw: bytes, spec: Role) -> bytes:
    need(spec.kind is Kind.CRLF, "CRLF_KIND")
    check_lf_text(raw)
    need(len(raw) + raw.count(b"\n") == spec.bytes, "CRLF_EXTENT")
    return raw.replace(b"\n", b"\r\n")


def pinned(raw: bytes, spec: Role) -> None:
    need(type(raw) is bytes and len(raw) == spec.bytes, "ROLE_EXTENT")
    need(hashlib.sha256(raw).hexdigest() == spec.sha256, "ROLE_DIGEST")
    if spec.forbid_expression and spec.kind in {Kind.YAML_LITERAL, Kind.HEREDOC, Kind.EXTERNAL, Kind.CONCAT, Kind.CRLF}:
        need(b"${{" not in raw, "ROLE_EXPRESSION")


def site_expected(site: Site, target: Role) -> bytes:
    need(type(site) is Site and type(site.kind) is SiteKind, "SITE_SHAPE")
    name(site.parent)
    name(site.target)
    need(
        site.parent != site.target
        and type(site.prefix) is bytes
        and 1 <= len(site.prefix) <= 512
        and type(site.suffix) is bytes
        and 1 <= len(site.suffix) <= 256
        and type(site.separator) is bytes
        and len(site.separator) <= 32
        and type(site.count) is int
        and 1 <= site.count <= MAX_MARKERS,
        "SITE_SHAPE",
    )
    number = str(target.bytes).encode("ascii")
    digest = target.sha256.encode("ascii")
    if site.kind is SiteKind.PAIR:
        need(site.separator != b"", "SITE_SEPARATOR")
        value = number + site.separator + digest
    elif site.kind is SiteKind.SHA256:
        need(site.separator == b"", "SITE_SEPARATOR")
        value = digest
    else:
        need(site.separator == b"", "SITE_SEPARATOR")
        value = number
    return site.prefix + value + site.suffix


def tuple_expected(site: PairTuple, specs: dict[str, Role]) -> bytes:
    need(type(site) is PairTuple and type(site.targets) is tuple and len(site.targets) == 2, "SITE_TUPLE")
    name(site.parent)
    for target in site.targets:
        name(target)
        need(target != site.parent and target in specs and specs[target].kind is not Kind.ROOT, "SITE_TARGET")
    need(len(set(site.targets)) == len(site.targets), "SITE_TUPLE")
    need(
        type(site.prefix) is bytes
        and 1 <= len(site.prefix) <= 512
        and type(site.suffix) is bytes
        and 1 <= len(site.suffix) <= 256
        and type(site.pair_separator) is bytes
        and 1 <= len(site.pair_separator) <= 32
        and type(site.between) is bytes
        and 1 <= len(site.between) <= 64
        and type(site.count) is int
        and 1 <= site.count <= MAX_MARKERS,
        "SITE_SHAPE",
    )
    pairs = [
        str(specs[target].bytes).encode("ascii") + site.pair_separator + specs[target].sha256.encode("ascii")
        for target in site.targets
    ]
    return site.prefix + site.between.join(pairs) + site.suffix


def root_anchor(site: RootAnchor, specs: dict[str, Role]) -> None:
    need(type(site) is RootAnchor, "ROOT_ANCHOR")
    name(site.parent)
    name(site.target)
    need(
        site.parent == "WORKFLOW" and site.target == "WRAPPER" and site.parent in specs and site.target in specs,
        "ROOT_ANCHOR",
    )
    root, target = specs[site.parent], specs[site.target]
    need(
        root.kind is Kind.ROOT
        and target.kind is Kind.YAML_LITERAL
        and target.parent == site.parent
        and type(site.root_sha256) is str
        and site.root_sha256 == root.sha256
        and type(site.target_bytes) is int
        and site.target_bytes == target.bytes
        and type(site.target_sha256) is str
        and site.target_sha256 == target.sha256
        and type(site.marker) is bytes
        and re.fullmatch(rb" +run: \|", site.marker) is not None
        and site.marker == target.marker
        and type(site.occurrence) is int
        and site.occurrence == target.occurrence == target.marker_count == 1,
        "ROOT_ANCHOR",
    )


def all_occurrences(raw: bytes, prefix: bytes, cap: int) -> list[int]:
    offsets = []
    offset = 0
    while True:
        found = raw.find(prefix, offset)
        if found < 0:
            return offsets
        need(len(offsets) < cap, "SITE_ROSTER")
        offsets.append(found)
        offset = found + 1


def verify(
    roles: tuple[Role, ...], sites: tuple[Site | PairTuple | RootAnchor, ...], inputs: dict[str, bytes]
) -> Receipt:
    """Check all declared roles and exact pin sites, not every possible syntax."""
    need(
        type(roles) is tuple
        and 1 < len(roles) <= MAX_ROLES
        and type(sites) is tuple
        and 1 <= len(sites) <= MAX_SITES
        and type(inputs) is dict,
        "PLAN_ROSTER",
    )
    bodies = {}
    specs = {}
    total = 0
    input_names = set()
    extraction_keys = set()
    root = 0
    for spec in roles:
        check_role(spec)
        need(spec.name not in specs and total + spec.bytes <= MAX_TOTAL, "PLAN_ROSTER")
        if spec.kind in {Kind.YAML_LITERAL, Kind.HEREDOC}:
            key = (spec.parent, spec.marker, spec.occurrence)
            need(key not in extraction_keys, "ROLE_EXTRACTION_DUPLICATE")
            extraction_keys.add(key)
        if spec.kind in {Kind.ROOT, Kind.EXTERNAL}:
            need(spec.name in inputs, "INPUT_ROSTER")
            raw = inputs[spec.name]
            input_names.add(spec.name)
            root += int(spec.kind is Kind.ROOT)
            if spec.kind is Kind.ROOT:
                pinned(raw, spec)
                text_lines(raw)
        elif spec.kind is Kind.CONCAT:
            raw = concat_roles(bodies, spec)
        else:
            need(spec.parent in bodies, "ROLE_PARENT")
            parent = bodies[spec.parent]
            if spec.kind is Kind.YAML_LITERAL:
                raw = yaml_literal(parent, spec)
            elif spec.kind is Kind.HEREDOC:
                raw = heredoc(parent, spec)
            elif spec.kind is Kind.BASE64:
                raw = decode_base64(parent, spec)
            elif spec.kind is Kind.CRLF:
                raw = crlf_role(parent, spec)
            else:
                raw = decode_gzip(parent, spec)
        pinned(raw, spec)
        specs[spec.name] = spec
        bodies[spec.name] = raw
        total += len(raw)
    need(root == 1 and input_names == inputs.keys(), "INPUT_ROSTER")
    checked = set()
    structural = set()
    site_prefixes = set()
    covered = {}
    edges = {key: set() for key in specs}
    for spec in specs.values():
        if spec.parent:
            edges[spec.parent].add(spec.name)
        for parent in spec.parents:
            edges[parent].add(spec.name)
    for site in sites:
        if type(site) is RootAnchor:
            root_anchor(site, specs)
            need(site.target not in checked and site.target not in structural, "ROOT_ANCHOR_DUPLICATE")
            structural.add(site.target)
            edges[site.parent].add(site.target)
            continue
        need(type(site) in {Site, PairTuple} and type(site.parent) is str and site.parent in specs, "SITE_ROSTER")
        if type(site) is Site:
            need(type(site.target) is str and site.target in specs, "SITE_ROSTER")
            targets = (site.target,)
            target = specs[site.target]
            need(target.kind is not Kind.ROOT, "SITE_TARGET")
            expected = site_expected(site, target)
        else:
            expected = tuple_expected(site, specs)
            targets = site.targets
        need(not any(target in structural for target in targets), "ROOT_ANCHOR_DUPLICATE")
        key = (site.parent, site.prefix)
        need(key not in site_prefixes, "SITE_DUPLICATE")
        site_prefixes.add(key)
        body = bodies[site.parent]
        offsets = all_occurrences(body, site.prefix, site.count)
        need(len(offsets) == site.count, "SITE_ROSTER")
        spans = covered.setdefault(site.parent, [])
        for offset in offsets:
            stop = offset + len(expected)
            need(body[offset:stop] == expected, "SITE_PIN")
            need(all(stop <= first or offset >= last for first, last in spans), "SITE_OVERLAP")
            spans.append((offset, stop))
        checked.update(targets)
        edges[site.parent].update(targets)
    need((checked | structural) == {key for key, spec in specs.items() if spec.kind is not Kind.ROOT}, "UNCOVERED_ROLE")
    incoming = dict.fromkeys(specs, 0)
    for children in edges.values():
        for child in children:
            incoming[child] += 1
    available = [key for key, count in incoming.items() if count == 0]
    consumed = 0
    while available:
        key = available.pop()
        consumed += 1
        for child in edges[key]:
            incoming[child] -= 1
            if incoming[child] == 0:
                available.append(child)
    need(consumed == len(specs), "SITE_CYCLE")
    return Receipt(
        "CONSISTENT_DECLARED_SOURCE_PLAN",
        len(roles),
        len(sites),
        total,
        "EXTERNAL_PRECONDITION",
        len(sites) - len(structural),
        len(structural),
    )
