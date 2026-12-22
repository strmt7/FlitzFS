#!/usr/bin/env python3
"""Find FlitzFS plans, evidence and source without printing full ledgers."""

import argparse
from collections import Counter, defaultdict
from io import BytesIO
import json
import os
from pathlib import Path, PurePosixPath
import re
import subprocess
import sys


ROOT = Path(__file__).resolve().parents[2]
STATE = "docs/DEVELOPMENT_STATE.json"
PLAN = "docs/DEVELOPMENT_PLAN.json"
REVIEW_DIRS = {".github", "cmake", "include", "src", "tests", "third_party", "tools"}
REVIEW_SUFFIXES = {".asm", ".c", ".cmake", ".cpp", ".h", ".hip", ".hpp",
                   ".inc", ".json", ".manifest", ".ps1", ".py", ".yml"}
REVIEW_LINK = r"^\| \[[^]]+\]\(\.\./\.\./([^)]+)\) \| `([a-f0-9]{40})` \| "
REVIEW_RANGE_ROW = re.compile(
    REVIEW_LINK + r"(?:Ranges )?([\d,]+–[\d,]+(?: · [\d,]+–[\d,]+)*) \|",
    re.MULTILINE,
)
REVIEW_LINES = 120
REVIEW_BYTES = 12 * 1024

FULL_COMMIT = re.compile(r"(?:[a-fA-F0-9]{40}|[a-fA-F0-9]{64})")
CHECKOUT_OVERRIDES = ("GIT_DIR", "GIT_WORK_TREE", "GIT_COMMON_DIR", "GIT_INDEX_FILE")
CHECKOUT_OK = "FlitzFS checkout matches the expected HEAD and is clean."
LOCAL_GIT = ("git", "--no-optional-locks", "--no-lazy-fetch", "--no-replace-objects")


class ContextParser(argparse.ArgumentParser):
    def error(self, message):
        # An invalid checkout invocation must not echo caller-supplied paths.
        if any(len(flag) > 2 and "--check-checkout".startswith(flag)
               for flag in (arg.partition("=")[0] for arg in sys.argv[1:])):
            self.exit(2, "FlitzFS checkout check failed: invalid arguments.\n")
        super().error(message)


def checkout_git(*args):
    result = subprocess.run(
        [*LOCAL_GIT, "-c", "core.fsmonitor=false", *args],
        cwd=ROOT, stdin=subprocess.DEVNULL, capture_output=True, timeout=5,
    )
    if result.returncode or result.stderr:
        raise ValueError("could not read Git checkout state")
    return result.stdout


def checkout_issue(expected):
    if not FULL_COMMIT.fullmatch(expected):
        return "expected a full SHA-1 or SHA-256 commit ID"
    if any(name in os.environ for name in CHECKOUT_OVERRIDES):
        return "Git checkout or index is overridden"

    def read_head():
        return checkout_git("rev-parse", "--verify", "HEAD").splitlines()

    try:
        scope = checkout_git("rev-parse", "--is-inside-work-tree", "--show-prefix")
        if scope.splitlines() != [b"true", b""]:
            return "not at the root of a Git worktree"
        pin = [expected.lower().encode("ascii")]
        if read_head() != pin:
            return "HEAD differs from the expected full commit"
        entries = checkout_git("ls-files", "-v", "-z").split(b"\0")
        if any(row[:1] == b"S" or row[:1].islower() for row in entries):
            return "the index hides changes to tracked paths"
        if checkout_git("status", "--porcelain=v1", "-z",
                        "--untracked-files=all", "--ignore-submodules=none"):
            return "checkout has tracked changes or non-ignored untracked files"
        if read_head() != pin:
            return "HEAD changed during the check"
    except (OSError, ValueError, subprocess.SubprocessError):
        return "Git could not verify the checkout"
    return None


def load(path):
    return json.loads((ROOT / path).read_text(encoding="utf-8"))


def git(*args):
    return subprocess.check_output([*LOCAL_GIT, *args], cwd=ROOT, stdin=subprocess.DEVNULL, timeout=5)


def package_location(contract, package_id):
    section = re.compile(rf"^## \d+\. {re.escape(package_id)}\b")
    with (ROOT / contract).open(encoding="utf-8") as source:
        for number, line in enumerate(source, 1):
            if section.match(line):
                return f"{contract}:{number}"
    raise ValueError(f"Package section missing from {contract}")


def print_package(package, contract):
    package_id = package["id"]
    print(f"{package_id} {package['title']} ({package['steps']} steps)")
    dependencies = package["completion_dependencies"]
    if dependencies:
        print("Completion depends on " + ", ".join(dependencies))
    print(package_location(contract, package_id))


def find_evidence(state, query):
    """Return the maintained path or exact commit receipt path."""
    from repo_evidence import locate

    return locate(state, query, git).path


def review_sources(tree):
    for entry in git("ls-tree", "-r", "-z", tree).split(b"\0"):
        if not entry:
            continue
        metadata, raw_path = entry.split(b"\t", 1)
        _, kind, blob = metadata.decode("ascii").split()
        if kind != "blob":
            continue
        path = PurePosixPath(raw_path.decode("utf-8"))
        relative = path.as_posix()
        if relative != "CMakeLists.txt" and path.parts[0] not in REVIEW_DIRS:
            continue
        if path.name == "CMakeLists.txt" or path.suffix in REVIEW_SUFFIXES:
            yield relative, blob


def review_revision(state, current):
    receipt = None if current else load(state["cloud_initial_release_code_review"])
    revision = "HEAD" if current else receipt["source_commit"]
    commit, tree = git("rev-parse", revision, f"{revision}^{{tree}}").decode("ascii").splitlines()
    if not current and tree != receipt["source_tree"]:
        raise ValueError("Review baseline tree differs from the inventory receipt")
    return commit, tree


def _source_batch(inventory):
    """Validate the complete batch and index offsets into its original bytes."""
    index = dict.fromkeys(blob for _, blob in inventory)
    request = "".join(f"{blob}\n" for blob in index).encode("ascii")
    result = subprocess.run([*LOCAL_GIT, "cat-file", "--batch"], cwd=ROOT, timeout=5,
                            check=True, input=request, stdout=subprocess.PIPE)
    with BytesIO(result.stdout) as stream:
        for expected in index:
            identity, kind, size = stream.readline().split()
            if identity.decode("ascii") != expected or kind != b"blob":
                raise ValueError(f"Source inventory expected blob {expected}")
            start = stream.tell()
            data = stream.read(int(size))
            if stream.read(1) != b"\n":
                raise ValueError(f"Incomplete canonical source for blob {expected}")
            index[expected] = len(data.splitlines()), start, start + len(data)
        if stream.read(1):
            raise ValueError("Unexpected object data after the source inventory")
    return result.stdout, index


def blob_line_counts(inventory):
    index = _source_batch(inventory)[1]
    for blob, (count, _, _) in index.items():
        yield blob, count


def print_review_summary(state):
    commit, tree = review_revision(state, current=False)
    ledger = (ROOT / state["release_code_review"]).read_text(encoding="utf-8")
    ranges = reviewed_ranges(ledger)
    inventory = list(review_sources(tree))
    lines = dict(blob_line_counts(inventory))
    sections = defaultdict(Counter)
    for path, blob in inventory:
        counts = sections[path.split("/", 1)[0]]
        counts["files"] += 1
        line_count = lines[blob]
        counts["lines"] += line_count
        covered = covered_line_count(path, line_count, ranges.get((path, blob), ()))
        if covered == line_count:
            counts["reviewed_files"] += 1
        counts["reviewed_lines"] += covered
    totals = sum(sections.values(), Counter())
    print(f"Baseline {commit} | tree {tree}")
    print("Path\tReviewed files\tPending files\tReviewed lines\tPending lines")
    for path, counts in [*sorted(sections.items()), ("Total", totals)]:
        print(f"{path}\t{counts['reviewed_files']}\t{counts['files'] - counts['reviewed_files']}\t"
              f"{counts['reviewed_lines']}\t{counts['lines'] - counts['reviewed_lines']}")
    print("File counts require complete coverage. Line counts include checked partial ranges.")


def reviewed_ranges(ledger):
    covered = {}
    for path, blob, text in REVIEW_RANGE_ROW.findall(ledger):
        ranges = covered.setdefault((path, blob), [])
        for span in text.split(" · "):
            first, last = (int(n.replace(",", "")) for n in span.split("–"))
            if first < 1 or last < first:
                raise ValueError(f"Invalid reviewed range for {path}")
            ranges.append((first, last))
    for ranges in covered.values():
        ranges.sort()
    return covered


def covered_line_count(path, line_count, ranges):
    total = last = 0
    for start, end in ranges:
        if end > line_count:
            raise ValueError(f"Reviewed range extends past the end of {path}")
        start = max(start, last + 1)
        if start <= end:
            total += end - start + 1
            last = end
    return total


def pending_position(first, after, ranges):
    for start, last in ranges:
        if first < start:
            return first, min(after, start)
        first = max(first, last + 1)
    return first, after


def print_source_window(path, blob, commit, first, basis, covered=(), *, source=None):
    lines = (git("cat-file", "blob", blob) if source is None else source).splitlines()
    if any(last > len(lines) for _, last in covered):
        raise ValueError(f"Reviewed range extends past the end of {path}")
    first, after = pending_position(first, len(lines) + 1, covered)
    if covered and first > len(lines):
        return False
    if first > len(lines):
        raise ValueError(f"{path} has {len(lines)} lines in the {basis} source")
    remaining = REVIEW_BYTES
    window = []
    end = min(after - 1, first - 1 + REVIEW_LINES)
    for number, line in enumerate(lines[first - 1:end], first):
        prefix = f"{number:6d}  "
        remaining -= len(prefix) + len(line) + 1
        if remaining < 0:
            break
        window.append(prefix + line.decode("utf-8"))
    if not window:
        raise ValueError(f"{path}:{first} exceeds the source window byte limit")
    last = first + len(window) - 1
    print(f"{path}:{first}-{last} of {len(lines)} | blob {blob} | {basis} {commit}")
    print("\n".join(window))
    next_line, _ = pending_position(last + 1, len(lines) + 1, covered)
    if next_line <= len(lines):
        print(f"Next source position  {path}:{next_line}")
    return True


def print_review_source(state, selector, *, current=False):
    scope, separator, position = selector.partition(":")
    first = int(position) if separator else 1
    scope = PurePosixPath(scope).as_posix()
    if first < 1:
        raise ValueError("Source line must be positive")
    basis = "current" if current else "baseline"
    commit, tree = review_revision(state, current)
    inventory = [(path, blob) for path, blob in review_sources(tree)
                 if path == scope or (not separator and (scope == "." or path.startswith(scope + "/")))]
    if not inventory:
        raise ValueError(f"No {basis} source matches {selector}")
    if separator:
        path, blob = inventory[0]
        print_source_window(path, blob, commit, first, basis)
        return
    ledger = (ROOT / state["release_code_review"]).read_text(encoding="utf-8")
    ranges = reviewed_ranges(ledger)
    payload, index = _source_batch(inventory)
    for path, blob in inventory:
        covered = ranges.get((path, blob), ())
        count, start, stop = index[blob]
        if covered_line_count(path, count, covered) < count:
            source = payload[start:stop]
            del payload, index
            print_source_window(path, blob, commit, first, basis, covered, source=source)
            return
    print(f"No pending {basis} source for {scope}")


def main():
    parser = ContextParser(description=__doc__)
    mode = parser.add_mutually_exclusive_group()
    mode.add_argument("--check-checkout", metavar="EXPECTED_FULL_COMMIT",
                      help="Check exact local HEAD and cleanliness without changing the checkout")
    mode.add_argument("--package", metavar="E01", help="Locate one work package and its dependencies")
    mode.add_argument("--packages", action="store_true", help="List work package IDs and titles")
    mode.add_argument("--evidence", metavar="KEY", help="Locate one receipt by state key or commit prefix")
    mode.add_argument("--evidence-paths", metavar="COMMIT", help="List JSON receipts changed by an exact commit")
    mode.add_argument("--evidence-index", nargs="+", metavar="KEY_OR_POINTER",
                      help="Describe a receipt or JSON Pointer and a bounded child page")
    mode.add_argument("--evidence-value", nargs=2, metavar=("KEY", "POINTER"),
                      help="Read an exact small JSON Pointer value; refuse oversized output")
    mode.add_argument("--review-next", metavar="PATH[:LINE]", nargs="?", const=".",
                      help="Read one pending baseline source window or revisit an exact file and line")
    mode.add_argument("--review-current", metavar="PATH[:LINE]", nargs="?", const=".",
                      help="Read one unreviewed Git HEAD source window or revisit an exact file and line")
    mode.add_argument("--review-summary", action="store_true", help="Count exact baseline review coverage by path")
    parser.add_argument("--offset", type=int, help="Index child offset (only with --evidence-index)")
    args = parser.parse_args()
    if args.offset is not None and not args.evidence_index:
        parser.error("--offset requires --evidence-index")
    if args.evidence_index and len(args.evidence_index) > 2:
        parser.error("--evidence-index takes a receipt key and optional JSON Pointer")
    if args.check_checkout is not None:
        if issue := checkout_issue(args.check_checkout):
            parser.exit(1, f"FlitzFS checkout check failed: {issue}.\n")
        print(CHECKOUT_OK)
        return

    from repo_evidence import bounded, commit_receipts, load_receipt, locate, render_index, render_value

    try:
        if args.package or args.packages:
            programme = load(PLAN)["execution_programme"]
            if args.packages:
                for package in programme["packages"]:
                    print(f"{package['id']} {package['title']}")
                return
            package = next((item for item in programme["packages"] if item["id"] == args.package.upper()), None)
            if package is None:
                parser.error("unknown package ID. Use --packages to list choices.")
            print_package(package, programme["contract"])
            return

        if args.evidence_paths:
            revision, paths = commit_receipts(args.evidence_paths, git)
            print(bounded("\n".join([revision, *paths]) + "\n"), end="")
            return
        state = load(STATE)
        if args.review_summary:
            print_review_summary(state)
            return
        current = args.review_current is not None
        if current or args.review_next is not None:
            selector = args.review_current if current else args.review_next
            print_review_source(state, selector, current=current)
            return
        if args.evidence_index or args.evidence_value:
            query, *pointers = args.evidence_index or args.evidence_value
            pointer = pointers[0] if pointers else ""
            location = locate(state, query, git)
            receipt = load_receipt(location, ROOT, git)
            text = (render_index(location, receipt, pointer, args.offset or 0) if args.evidence_index
                    else render_value(receipt, pointer))
            print(text, end="")
            return
        if args.evidence:
            location = locate(state, args.evidence, git)
            if not location.revision and not (ROOT / location.path).is_file():
                raise ValueError("The selected evidence file is missing")
            print(location.path)
            return

        head = git("rev-parse", "--short", "HEAD").decode("ascii").strip()
        print(f"FlitzFS {head} | {state['goal_status']} | ledger updated {state['updated']}")
        print("Working rules  AGENTS.md")
        print(f"Cloud handoff  {state['cloud_handoff']}")
        print(f"Product overview  {state['assessment']}")
        print(f"Source review  {state['source_and_portability_review']}")
        if review := state.get("release_code_review"):
            print(f"Release code review  {review}")
        if handoff := state.get("cpu_continuation_plan"):
            print(f"CPU implementation plan  {handoff}")
        print(f"Release gates  {state['release_execution_plan']}#current-gate-ledger")
        print("Component contracts  docs/reference/README.md")
        print("Targeted lookup  --packages, --package E01, --evidence KEY, --evidence-index KEY [POINTER], --evidence-value KEY POINTER, --evidence-paths COMMIT, --review-summary, --review-next PATH, --review-current PATH")
    except (KeyError, OSError, ValueError, subprocess.SubprocessError) as error:
        parser.exit(1, f"FlitzFS context lookup failed: {error}\n")


if __name__ == "__main__":
    main()
