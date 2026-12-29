"""Original common CMake-lint route, exact paid-free developer tooling only.

Pure event/tree/diff/report parsers plus a closed hosted CLI. No CMake configure,
build, product execution, upload, alert suppression, or repository mutation.
"""
import errno
import json
import os
import re
import stat
import sys
from collections import Counter
from dataclasses import dataclass
from hashlib import sha256
from pathlib import Path

EVENT_CAP = 8 * 1024 * 1024
TREE_CAP = 4 * 1024 * 1024
REPORT_CAP = 2 * 1024 * 1024
SOURCE_CAP = 1024 * 1024
TOTAL_CAP = 4 * 1024 * 1024
ROLE_CAP = 256
ROW_CAP = 8192
DIAGNOSTIC_CAP = 5000
REPOSITORIES = {"strmt7/FlitzFS": 40, "strmt7/FlitzRAM": 64, "strmt7/FlitzZip": 40}
CONTROL = frozenset({
    b".gitattributes",
    b".gitmodules",
    b"LICENSING.md",
    b".github/workflows/flitz-cmake-lint.yml",
    b".github/requirements/requirements-cmake-lint-linux.txt",
    b"tools/ci/flitz_cmake_lint_route.py",
    b"tools/ci/test_flitz_cmake_lint_route.py",
})
FULL_REASONS = frozenset({
    "FULL_MANUAL", "FULL_SCHEDULE", "FULL_FORCED", "FULL_NEW",
    "FULL_BASE_UNAVAILABLE", "FULL_NONANCESTOR", "FULL_DIFF_UNAVAILABLE", "FULL_ROUTE_CHANGED",
})
PATH_RE = re.compile(rb"[A-Za-z0-9._-]+(?:/[A-Za-z0-9._-]+)*\Z")
CONFIG_RE = re.compile(rb"\.?cmake-(?:format|lint)\.(?:json|py|ya?ml)\Z", re.I)
SUPPRESSION_RE = re.compile(rb"cmake[-_ ]?lint\s*:|(?:cmake-format|cmf)\s*:\s*off", re.I)
DIAG = re.compile(r"(?:([0-9]{2,7})(?:,([0-9]{2,7}))?:|:)? \[([CERW][0-9]{4})\] ([^\r\n]+)\Z")
CATEGORIES = {"C": "Convention", "E": "Error", "R": "Refactor", "W": "Warning"}
INDENT_CARET = re.compile(r"( {0,4096})\^----(.{1,8192})\Z")
INDENT_NODE = re.compile(r"([A-Za-z][A-Za-z0-9_]{0,62}Node): ([0-9]{1,7}):([0-9]{1,7})\Z")


class Hold(ValueError):
    """Fixed typed admission or operational refusal."""


def need(ok, reason):
    if not ok:
        raise Hold(reason)


def exact_dict(pairs):
    result = {}
    for key, value in pairs:
        need(type(key) is str and key not in result, "JSON_DUPLICATE")
        result[key] = value
    return result


def bad_constant(_value):
    raise Hold("JSON_NONFINITE")


def strict_json(data, cap):
    need(type(data) is bytes and 0 < len(data) <= cap, "JSON_EXTENT")
    try:
        value = json.loads(data.decode("utf-8", errors="strict"), object_pairs_hook=exact_dict,
                           parse_constant=bad_constant)
    except (UnicodeError, json.JSONDecodeError, RecursionError, ValueError) as error:
        if isinstance(error, Hold):
            raise
        raise Hold("JSON_SHAPE") from None
    need(type(value) is dict, "JSON_SHAPE")
    return value


def native(value, width, allow_zero=False):
    return (type(value) is str and type(width) is int and width in (40, 64) and type(allow_zero) is bool and
            re.fullmatch(r"[0-9a-f]{" + str(width) + r"}", value) is not None and
            (allow_zero or value != "0" * width))


def event_mode(data, repo, event, ref, head, workflow_head):
    need(type(repo) is str and repo in REPOSITORIES, "REPOSITORY")
    width = REPOSITORIES[repo]
    need(all(type(x) is str for x in (event, ref, head, workflow_head)), "CONTEXT_TYPE")
    need(ref == "refs/heads/main" and native(head, width) and workflow_head == head, "HEAD")
    obj = strict_json(data, EVENT_CAP)
    origin = obj.get("repository")
    need(type(origin) is dict and origin.get("full_name") == repo and origin.get("private") is False,
         "PUBLIC_REPOSITORY")
    if event == "workflow_dispatch":
        return "FULL_MANUAL", None
    if event == "schedule":
        return "FULL_SCHEDULE", None
    need(event == "push" and obj.get("ref") == ref and obj.get("after") == head, "PUSH")
    need(obj.get("deleted") is False and type(obj.get("forced")) is bool and type(obj.get("created")) is bool,
         "PUSH")
    before = obj.get("before")
    need(native(before, width, allow_zero=True), "BEFORE")
    if obj["forced"]:
        return "FULL_FORCED", None
    if obj["created"] or before == "0" * width:
        return "FULL_NEW", None
    need(before != head, "PUSH")
    return "CHANGED", before


def nul_rows(data, cap):
    need(type(data) is bytes and len(data) <= cap, "ROSTER_EXTENT")
    if not data:
        return ()
    need(data.endswith(b"\0"), "ROSTER_TERMINATOR")
    rows = tuple(data[:-1].split(b"\0"))
    need(all(rows) and len(rows) <= 100_000, "ROSTER_SHAPE")
    return rows


def valid_path(path):
    need(type(path) is bytes and 0 < len(path) <= 1024 and PATH_RE.fullmatch(path), "CMAKE_PATH")
    need(all(x not in (b".", b"..") and not x.startswith(b"-") for x in path.split(b"/")), "CMAKE_PATH")
    return path.decode("ascii")


def cmake_role(path):
    need(type(path) is bytes, "CMAKE_PATH")
    name = path.rsplit(b"/", 1)[-1]
    looks = name.lower() == b"cmakelists.txt" or name.lower().endswith(b".cmake")
    if not looks:
        return False
    valid_path(path)
    if path.startswith(b"third_party/"):
        return False
    need(not path.lower().startswith(b"third_party/"), "THIRD_PARTY_ALIAS")
    need(name == b"CMakeLists.txt" or name.endswith(b".cmake"), "CMAKE_CASE")
    return True


def config_role(path):
    need(type(path) is bytes, "CONFIG_PATH")
    return CONFIG_RE.fullmatch(path.rsplit(b"/", 1)[-1]) is not None


@dataclass(frozen=True, slots=True)
class Entry:
    path: str
    native: str
    size: int


def decimal(raw, cap):
    need(type(raw) is bytes and re.fullmatch(rb"(?:0|[1-9][0-9]{0,8})", raw) is not None, "DECIMAL")
    value = int(raw)
    need(value <= cap, "DECIMAL")
    return value


def tree_roster(data, width):
    need(type(width) is int and width in (40, 64), "NATIVE_FORMAT")
    complete = set()
    folded = set()
    entries = []
    for row in nul_rows(data, TREE_CAP):
        fields = row.split(b"\t", 1)
        need(len(fields) == 2, "TREE_ROW")
        meta, path = fields
        need(path not in complete and 0 < len(path) <= 1024, "TREE_DUPLICATE")
        complete.add(path)
        fields = meta.split()
        need(len(fields) == 4, "TREE_ROW")
        mode, role, oid, size = fields
        try:
            native_id = oid.decode("ascii")
        except UnicodeError:
            raise Hold("NATIVE_FORMAT") from None
        need(native(native_id, width), "NATIVE_FORMAT")
        need((mode, role) in ((b"100644", b"blob"), (b"100755", b"blob"),
                              (b"120000", b"blob"), (b"160000", b"commit")), "TREE_MODE")
        if config_role(path):
            valid_path(path)
            if not path.startswith(b"third_party/"):
                raise Hold("CONFIG_UNREVIEWED")
        if not cmake_role(path):
            continue
        need((mode, role) == (b"100644", b"blob"), "CMAKE_MODE")
        name = valid_path(path)
        need(name.casefold() not in folded, "CMAKE_ALIAS")
        folded.add(name.casefold())
        extent = decimal(size, SOURCE_CAP)
        need(extent > 0, "CMAKE_EXTENT")
        entries.append(Entry(name, native_id, extent))
    need(0 < len(entries) <= ROLE_CAP and sum(x.size for x in entries) <= TOTAL_CAP, "CMAKE_ROSTER")
    return tuple(sorted(entries, key=lambda x: x.path))


def changed_set(raw):
    rows = nul_rows(raw, TREE_CAP)
    need(len(set(rows)) == len(rows) and all(0 < len(x) <= 1024 for x in rows), "DIFF_DUPLICATE")
    # Any path resembling a CMake listfile is subject to the same lexical policy,
    # even if deleted from the selected tree. Never turn a malformed name into a skip.
    for path in rows:
        cmake_role(path)
    return frozenset(rows)


@dataclass(frozen=True, slots=True)
class Route:
    reason: str
    all_count: int
    selected: tuple
    deleted_cmake: int

    @property
    def should_run(self):
        return bool(self.selected)


def route(entries, mode, changes):
    need(type(entries) is tuple and 0 < len(entries) <= ROLE_CAP, "CMAKE_ROSTER")
    need(all(type(x) is Entry for x in entries), "CMAKE_ROSTER")
    for item in entries:
        need(type(item.path) is str and item.path.isascii() and type(item.native) is str and
             native(item.native, len(item.native)) and type(item.size) is int and
             0 < item.size <= SOURCE_CAP, "CMAKE_ROSTER")
        need(cmake_role(item.path.encode("ascii")), "CMAKE_ROSTER")
    need(len({x.path.casefold() for x in entries}) == len(entries) and
         tuple(x.path for x in entries) == tuple(sorted(x.path for x in entries)) and
         sum(x.size for x in entries) <= TOTAL_CAP, "CMAKE_ROSTER")
    need(type(changes) is frozenset and all(type(x) is bytes for x in changes), "DIFF_SHAPE")
    for path in changes:
        need(0 < len(path) <= 1024, "DIFF_SHAPE")
        cmake_role(path)
    need(type(mode) is str and (mode == "CHANGED" or mode in FULL_REASONS), "MODE")
    if mode != "CHANGED":
        need(not changes, "FULL_DIFF")
        return Route(mode, len(entries), entries, 0)
    if changes.intersection(CONTROL) or any(config_role(x) for x in changes):
        return Route("FULL_ROUTE_CHANGED", len(entries), entries, 0)
    current = {x.path.encode("ascii") for x in entries}
    deleted = sum(cmake_role(x) and x not in current for x in changes)
    chosen = tuple(x for x in entries if x.path.encode("ascii") in changes)
    return Route("CHANGED" if chosen else "NOT_RUN_NO_SELECTED_CMAKE_FILES", len(entries), chosen, deleted)


def selection_bytes(entries):
    return b"".join(x.path.encode("ascii") + b"\0" + x.native.encode("ascii") + b"\0" +
                    str(x.size).encode("ascii") + b"\0" for x in entries)


def parse_selection(raw, width):
    need(type(width) is int and width in (40, 64), "NATIVE_FORMAT")
    rows = nul_rows(raw, TREE_CAP)
    need(len(rows) % 3 == 0 and len(rows) // 3 <= ROLE_CAP, "SELECTION_SHAPE")
    result = []
    observed = set()
    for i in range(0, len(rows), 3):
        path, oid, size = rows[i:i + 3]
        name = valid_path(path)
        need(cmake_role(path) and name.casefold() not in observed, "SELECTION_PATH")
        observed.add(name.casefold())
        try:
            native_id = oid.decode("ascii")
        except UnicodeError:
            raise Hold("NATIVE_FORMAT") from None
        need(native(native_id, width), "NATIVE_FORMAT")
        n = decimal(size, SOURCE_CAP)
        need(n > 0, "CMAKE_EXTENT")
        result.append(Entry(name, native_id, n))
    need(tuple(x.path for x in result) == tuple(sorted(x.path for x in result)) and
         sum(x.size for x in result) <= TOTAL_CAP, "SELECTION_ROSTER")
    return tuple(result)


@dataclass(frozen=True, slots=True)
class Finding:
    path: str
    line: int
    column: int
    code: str
    late_closer: bool = False


def late_closer_indent(source_rows, line, column):
    """Exact simple quoted argument followed immediately by final ')' only.

    Upstream v0.6.13 can report a later token's position together with
    a stored leading whitespace token. A closed source spelling, not a
    shorter report row by itself, is required for this narrow grammar.
    No extra token, escape, unquoted value, comment or line continuation.
    """
    if not (1 <= line <= len(source_rows) and 1 <= column <= ROW_CAP):
        return None
    row = source_rows[line - 1]
    if len(row) > ROW_CAP or column != len(row) - 1 or row[column] != ")":
        return None
    leading = len(row) - len(row.lstrip(" "))
    if not 1 <= leading <= 4096 or leading >= column:
        return None
    quote = row[leading:column]
    if len(quote) < 3 or quote[0] != '"' or quote[-1] != '"':
        return None
    if any(not 32 <= ord(ch) <= 126 or ch in ('"', "\\") for ch in quote[1:-1]):
        return None
    return leading


def consume_indent_record(rows, idx, line, column, source):
    """Source-bound C0307 one-line token or exact late closer.

    Upstream v0.6.13 prints the stored indentation and token spelling,
    caret context and a final newline. The existing leading-token branch
    is unchanged; only an exact quoted-argument final closer can enter
    the narrow late-token branch. Multiline or unknown shapes remain holds.
    """
    need(type(source) is bytes and 0 < len(source) <= SOURCE_CAP,
         "LINT_INDENT_SOURCE")
    need(type(line) is int and 1 <= line <= 1_000_000 and
         type(column) is int and 1 <= column <= ROW_CAP, "LINT_INDENT_LOCATION")
    need(idx + 2 < len(rows), "LINT_INDENT_SHAPE")
    snippet, caret, blank = rows[idx:idx + 3]
    need(blank == "", "LINT_INDENT_SHAPE")
    leading_shape = (len(snippet) > column and snippet[:column] == " " * column and
                     snippet[column] != " ")
    late = not leading_shape
    try:
        source_rows = source.decode("utf-8", errors="strict").split("\n")
    except UnicodeError:
        raise Hold("LINT_INDENT_SHAPE" if late else "LINT_INDENT_SOURCE") from None
    if not late:
        need(line <= len(source_rows) and source_rows[line - 1].startswith(snippet),
             "LINT_INDENT_SOURCE")
        actual_indent = column
    else:
        bound = late_closer_indent(source_rows, line, column)
        need(bound is not None and snippet == " " * bound + ")", "LINT_INDENT_SHAPE")
        actual_indent = bound
    match = INDENT_CARET.fullmatch(caret)
    need(match is not None, "LINT_INDENT_CARET")
    spaces, context = match.groups()
    desired = len(spaces)
    need(desired % 2 == 0 and desired != actual_indent, "LINT_INDENT_CARET")
    if context == ">":
        # StatementNode's direct RPAREN TreeNode is outside ArgGroupNode.
        need(not late, "LINT_INDENT_CONTEXT")
        need(desired > actual_indent, "LINT_INDENT_CARET")
    else:
        stack = context.split("->")
        need(1 <= len(stack) <= 64, "LINT_INDENT_CONTEXT")
        last = None
        for ordinal, node in enumerate(stack):
            match = INDENT_NODE.fullmatch(node)
            need(match is not None, "LINT_INDENT_CONTEXT")
            node_name, row_text, col_text = match.groups()
            row_number, col_number = int(row_text), int(col_text)
            need(str(row_number) == row_text and str(col_number) == col_text and
                 1 <= row_number <= len(source_rows) and
                 0 <= col_number <= len(source_rows[row_number - 1]), "LINT_INDENT_CONTEXT")
            if ordinal == 0:
                need(node_name == "BodyNode", "LINT_INDENT_CONTEXT")
            last = (row_number, col_number)
        need(last == (line, column), "LINT_INDENT_CONTEXT")
        if late:
            # StatementNode creates a plain TreeNode(RPAREN), whose first
            # child is the closing token at this exact source location.
            need(node_name == "TreeNode", "LINT_INDENT_CONTEXT")
    return idx + 3, late


def closed_indent_shape(rows, idx, line, column, source, message, path_ordinal, diagnostic_ordinal):
    """Classify a previously refused C0307 shape; never admit or echo text.

    The report and source have already passed outer primitive-type and size
    gates. At most eight continuation-row classes are exposed. A source
    prefix match is evidence for later review, not token or grammar authority.
    """
    if message != "Bad indentation:":
        reason = "HEADER_MESSAGE"
    elif source is None:
        reason = "SOURCE_NONE"
    elif idx + 2 >= len(rows):
        reason = "TAIL_SHORT"
    else:
        snippet, _caret, blank = rows[idx:idx + 3]
        if blank != "":
            reason = "EXPECTED_BLANK"
        elif len(snippet) <= column:
            reason = "SNIPPET_SHORT"
        elif snippet[:column] != " " * column:
            reason = "SPACE_PREFIX"
        elif snippet[column] == " ":
            reason = "COLUMN_SPACE"
        else:
            reason = "UNCLASSIFIED_SHAPE"
    source_rows = ()
    if source is not None:
        try:
            source_rows = source.decode("utf-8", errors="strict").split("\n")
        except UnicodeError:
            pass
    classes = []
    for offset in range(8):
        if idx + offset >= len(rows):
            classes.append("EOF")
            break
        row = rows[idx + offset]
        ordinal = line - 1 + offset
        if not row:
            kind = "EMPTY"
        elif INDENT_CARET.fullmatch(row) is not None:
            kind = "CARET"
        elif line > 0 and ordinal < len(source_rows):
            actual = source_rows[ordinal]
            if actual == row:
                kind = "SOURCE_EXACT"
            elif actual.startswith(row):
                kind = "SOURCE_PREFIX"
            else:
                kind = "OTHER"
        else:
            kind = "OTHER"
        classes.append(kind)
    extra = ""
    if source_rows and idx < len(rows):
        bound = late_closer_indent(source_rows, line, column)
        if bound is not None:
            relation = ("EXACT_CLOSER_SNIPPET" if rows[idx] == " " * bound + ")"
                        else "SNIPPET_NOT_EXACT")
            extra = (f" lateRelation={relation} leadingChars={bound} "
                     f"expectedSnippetChars={bound + 1} observedSnippetChars={len(rows[idx])} "
                     f"sourceLineChars={len(source_rows[line - 1])}")
    return Hold(
        f"LINT_INDENT_SHAPE pathOrdinal={path_ordinal} diagnosticOrdinal={diagnostic_ordinal} "
        f"reportRowOrdinal={idx} line={line} column={column} reason={reason} "
        f"probe={','.join(classes)}{extra}"
    )


def parse_report(raw, stderr, rc, paths, sources=None):
    need(type(rc) is int and rc in (0, 1), "LINT_EXIT")
    need(type(stderr) is bytes and not stderr, "LINT_STDERR")
    need(type(raw) is bytes and 0 < len(raw) <= REPORT_CAP and raw.endswith(b"\n"), "LINT_EXTENT")
    need(type(paths) is tuple and 0 < len(paths) <= ROLE_CAP and all(type(x) is str for x in paths),
         "LINT_ROSTER")
    need(len(set(paths)) == len(paths), "LINT_ROSTER")
    if sources is not None:
        need(type(sources) is tuple and len(sources) == len(paths) and
             all(type(body) is bytes and 0 < len(body) <= SOURCE_CAP for body in sources) and
             sum(len(body) for body in sources) <= TOTAL_CAP, "LINT_INDENT_SOURCE")
    try:
        text = raw.decode("utf-8", errors="strict")
    except UnicodeError:
        raise Hold("LINT_UTF8") from None
    need(not any(ord(c) < 32 and c != "\n" for c in text) and "\x7f" not in text, "LINT_CONTROL")
    rows = text.split("\n")
    need(rows[-1] == "" and all(len(line) <= ROW_CAP for line in rows), "LINT_ROW")
    rows = rows[:-1]
    idx = 0

    def take(value):
        nonlocal idx
        need(idx < len(rows) and rows[idx] == value, "LINT_SHAPE")
        idx += 1

    findings = []
    counts = Counter()
    for path_ordinal, path in enumerate(paths):
        need(path.isascii() and cmake_role(path.encode("ascii")), "LINT_PATH")
        valid_path(path.encode("ascii"))
        take(path)
        take("=" * len(path))
        while idx < len(rows) and rows[idx] != "":
            row = rows[idx]
            idx += 1
            prefix = path + ":"
            need(row.startswith(prefix), "LINT_PATH")
            match = DIAG.fullmatch(row[len(prefix):])
            need(match is not None, "LINT_DIAGNOSTIC")
            line, column, code, message = match.groups()
            line_number, column_number = int(line or 0), int(column or 0)
            late = False
            if code == "C0307":
                source = None if sources is None else sources[path_ordinal]
                try:
                    need(message == "Bad indentation:" and source is not None, "LINT_INDENT_SHAPE")
                    idx, late = consume_indent_record(rows, idx, line_number, column_number, source)
                except Hold as error:
                    if error.args != ("LINT_INDENT_SHAPE",):
                        raise
                    raise closed_indent_shape(
                        rows, idx, line_number, column_number, source, message,
                        path_ordinal, len(findings)
                    ) from None
            findings.append(Finding(path, line_number, column_number, code, late))
            counts[code[0]] += 1
            need(len(findings) <= DIAGNOSTIC_CAP, "LINT_COUNT")
        take("")
    take("Summary")
    take("=======")
    take("files scanned: " + str(len(paths)))
    take("found lint:")
    for key in sorted(counts):
        take("  " + CATEGORIES[key].rjust(10) + ": " + str(counts[key]))
    take("")
    need(idx == len(rows), "LINT_TRAILING")
    need((rc == 0 and not findings) or (rc == 1 and findings), "LINT_EXIT_MISMATCH")
    return tuple(findings)


def mark(info):
    return tuple(str(x) for x in (info.st_dev, info.st_ino, info.st_mode, info.st_uid, info.st_gid,
                                  info.st_nlink, info.st_size, info.st_ctime_ns, info.st_mtime_ns))


def read_held(path, cap):
    """One exact private/source file, stable two reads and known single retirement.

    A failure is sticky to the caller. No successor, path fallback or close retry.
    Separate invocations are explicit pre/post checks, not held-through-tool proof.
    """
    fd = os.open(path, os.O_RDONLY | os.O_NONBLOCK | os.O_NOFOLLOW | os.O_CLOEXEC)
    info = os.fstat(fd)
    stamp = mark(info)
    need(stat.S_ISREG(info.st_mode) and info.st_nlink == 1 and 0 <= info.st_size <= cap, "FILE_SHAPE")
    need(mark(os.stat(path, follow_symlinks=False)) == stamp, "FILE_NAME")

    def read_exact():
        os.lseek(fd, 0, os.SEEK_SET)
        output = bytearray()
        while len(output) < info.st_size:
            chunk = os.read(fd, min(65_536, info.st_size - len(output)))
            need(bool(chunk), "FILE_EOF")
            output.extend(chunk)
        need(not os.read(fd, 1), "FILE_EOF")
        return bytes(output)

    body = read_exact()
    need(mark(os.fstat(fd)) == stamp and read_exact() == body and mark(os.fstat(fd)) == stamp, "FILE_REPEAT")
    need(mark(os.stat(path, follow_symlinks=False)) == stamp, "FILE_NAME")
    os.close(fd)
    try:
        os.fstat(fd)
    except OSError as error:
        need(error.errno == errno.EBADF, "FILE_CLOSE")
    else:
        raise Hold("FILE_CLOSE")
    need(mark(os.stat(path, follow_symlinks=False)) == stamp, "FILE_POST")
    return body, stamp


def exclusive(path, body):
    fd = os.open(path, os.O_WRONLY | os.O_CREAT | os.O_EXCL | os.O_NOFOLLOW | os.O_CLOEXEC, 0o400)
    offset = 0
    while offset < len(body):
        count = os.write(fd, body[offset:])
        need(count > 0, "WRITE")
        offset += count
    os.fsync(fd)
    info = os.fstat(fd)
    need(info.st_size == len(body) and stat.S_IMODE(info.st_mode) == 0o400, "WRITE")
    os.close(fd)
    try:
        os.fstat(fd)
    except OSError as error:
        need(error.errno == errno.EBADF, "WRITE_CLOSE")
    else:
        raise Hold("WRITE_CLOSE")
    need(mark(os.stat(path, follow_symlinks=False)) == mark(info), "WRITE_POST")


def private_root(path):
    root = Path(path)
    need(root.is_absolute() and str(root.resolve(strict=True)) == str(root), "PRIVATE_ROOT")
    mode = root.stat().st_mode
    need(stat.S_ISDIR(mode) and stat.S_IMODE(mode) == 0o700, "PRIVATE_ROOT")
    return root


def source_receipt(root, entries, *, collect=False):
    need(type(collect) is bool, "SOURCE_COLLECT")
    result = []
    source_bodies = []
    for item in entries:
        name = root / item.path
        need(name.is_absolute() and str(name.resolve(strict=True)) == str(name), "SOURCE_PATH")
        body, stamp = read_held(name, SOURCE_CAP)
        need(len(body) == item.size and stat.S_IMODE(int(stamp[2])) == 0o400, "SOURCE_EXTENT")
        need(not body.startswith(b"\xef\xbb\xbf") and b"\0" not in body and b"\r" not in body,
             "SOURCE_ENCODING")
        try:
            body.decode("utf-8", errors="strict")
        except UnicodeError:
            raise Hold("SOURCE_ENCODING") from None
        need(SUPPRESSION_RE.search(body) is None, "SOURCE_SUPPRESSION_UNREVIEWED")
        result.append({"path": item.path, "native": item.native, "bytes": item.size,
                       "sha256": sha256(body).hexdigest(), "mark": stamp})
        if collect:
            source_bodies.append(body)
    if collect:
        need(sum(len(body) for body in source_bodies) <= TOTAL_CAP, "SOURCE_COLLECT")
        return result, tuple(source_bodies)
    return result


def canonical_json(obj):
    return (json.dumps(obj, sort_keys=True, separators=(",", ":"), ensure_ascii=True) + "\n").encode("ascii")


def run_supplier(root, entries):
    """Separate explicitly authorized tool execution; no product import or CMake invocation."""
    need(sys.version_info[:3] == (3, 14, 8) and sys.flags.isolated and sys.flags.no_site and
         sys.dont_write_bytecode, "PYTHON_RUNTIME")
    vendor = root / "vendor"
    need(vendor.is_dir() and vendor.resolve(strict=True) == vendor, "VENDOR")
    config = root / "default.json"
    cfg, _ = read_held(config, 32)
    need(cfg == b"{}\n", "CONFIG")
    inputs = private_root(str(root / "inputs"))
    need(Path.cwd().resolve() == inputs, "TOOL_CWD")
    # Exact private wheel installation, not current directory or user-site import.
    from importlib.metadata import distributions
    from importlib.util import find_spec

    inventory = [(d.metadata["Name"].lower(), d.version) for d in distributions(path=[str(vendor)])]
    need(sorted(inventory) == [("cmakelang", "0.6.13"), ("six", "1.17.0")], "VENDOR_ROSTER")
    sys.path.append(str(vendor))
    for module_name in ("cmakelang", "six"):
        spec = find_spec(module_name)
        need(spec is not None and type(spec.origin) is str and
             vendor in Path(spec.origin).resolve(strict=True).parents, "VENDOR_ORIGIN")
    import cmakelang
    import six
    from cmakelang.lint.__main__ import main as lint_main

    need(cmakelang.__version__ == "0.6.13" and six.__version__ == "1.17.0", "TOOL_VERSION")
    for module in (cmakelang, six):
        origin = Path(module.__file__).resolve(strict=True)
        need(vendor in origin.parents, "VENDOR_ORIGIN")
    sys.argv = ["cmake-lint", "--config-files", str(config), "--"] + [x.path for x in entries]
    return lint_main()


def main(argv):
    need(type(argv) is list and all(type(x) is str for x in argv) and len(argv) >= 1, "ARGV")
    command = argv[0]
    if command == "event":
        need(len(argv) == 7, "ARGV")
        body, _ = read_held(argv[1], EVENT_CAP)
        mode, base = event_mode(body, *argv[2:])
        print(base if mode == "CHANGED" else mode)
        return 0
    need(len(argv) >= 3, "ARGV")
    root = private_root(argv[1])
    need(argv[2] in ("40", "64"), "NATIVE_FORMAT")
    width = int(argv[2])
    if command == "plan":
        need(len(argv) == 4, "ARGV")
        tree, _ = read_held(root / "tree", TREE_CAP)
        changes, _ = read_held(root / "changes", TREE_CAP)
        plan = route(tree_roster(tree, width), argv[3], changed_set(changes))
        body = selection_bytes(plan.selected)
        exclusive(root / "selection", body)
        print(f"plan={plan.reason} all={plan.all_count} selected={len(plan.selected)} "
              f"deleted={plan.deleted_cmake} selection_sha256={sha256(body).hexdigest()}")
        return 0
    selected, _ = read_held(root / "selection", TREE_CAP)
    entries = parse_selection(selected, width)
    need(bool(entries), "EMPTY_SELECTION")
    if command in ("pre", "post"):
        need(len(argv) == 3, "ARGV")
        rows = source_receipt(private_root(str(root / "inputs")), entries)
        body = canonical_json({"roles": rows})
        if command == "pre":
            exclusive(root / "source-receipt.json", body)
        else:
            old, _ = read_held(root / "source-receipt.json", REPORT_CAP)
            need(old == body, "SOURCE_POST")
        print(f"source_{command}={len(rows)} bytes={sum(x.size for x in entries)} "
              f"receipt_sha256={sha256(body).hexdigest()}")
        return 0
    if command == "invoke":
        need(len(argv) == 3, "ARGV")
        return run_supplier(root, entries)
    if command == "report":
        need(len(argv) == 4 and argv[3] in ("0", "1", "2"), "ARGV")
        raw, _ = read_held(root / "stdout", REPORT_CAP)
        stderr, _ = read_held(root / "stderr", REPORT_CAP)
        rows, sources = source_receipt(private_root(str(root / "inputs")), entries, collect=True)
        previous, _ = read_held(root / "source-receipt.json", REPORT_CAP)
        need(canonical_json({"roles": rows}) == previous, "SOURCE_POST")
        findings = parse_report(raw, stderr, int(argv[3]), tuple(x.path for x in entries), sources)
        for item in findings:
            print(f"{item.path}:{item.line}:{item.column} [{item.code}]")
        print(f"cmake_lint_version=0.6.13 files={len(entries)} diagnostics={len(findings)} "
              f"exit={argv[3]} late_closer_bound={sum(x.late_closer for x in findings)} "
              "scope=SELECTED_SOURCE_ONLY")
        return int(argv[3])
    raise Hold("ARGV")


if __name__ == "__main__":
    try:
        sys.exit(main(sys.argv[1:]))
    except Hold as error:
        print(f"HOLD: {error}", file=sys.stderr)
        sys.exit(78)
    except (OSError, UnicodeError, ValueError):
        print("HOLD: CLOSED_OPERATIONAL_FAILURE", file=sys.stderr)
        sys.exit(78)
