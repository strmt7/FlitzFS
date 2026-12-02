#!/usr/bin/env python3
"""Find FlitzFS plans, evidence and source without printing full ledgers."""

import argparse
import json
from pathlib import Path, PurePosixPath
import re
import subprocess


ROOT = Path(__file__).resolve().parents[2]
STATE = "docs/DEVELOPMENT_STATE.json"
PLAN = "docs/DEVELOPMENT_PLAN.json"
REVIEW_DIRS = {".github", "cmake", "include", "src", "tests", "third_party", "tools"}
REVIEW_SUFFIXES = {".asm", ".c", ".cmake", ".cpp", ".h", ".hip", ".hpp",
                   ".inc", ".json", ".manifest", ".ps1", ".py", ".yml"}
REVIEW_LINK = r"^\| \[[^]]+\]\(\.\./\.\./([^)]+)\) \| `([a-f0-9]{40})` \| "
REVIEW_ROW = re.compile(REVIEW_LINK + r"1–[\d,]+ \|", re.MULTILINE)
REVIEW_RANGE_ROW = re.compile(
    REVIEW_LINK + r"Ranges ([\d,]+–[\d,]+(?: · [\d,]+–[\d,]+)*) \|",
    re.MULTILINE,
)
REVIEW_LINES = 120
REVIEW_BYTES = 12 * 1024


def load(path):
    return json.loads((ROOT / path).read_text(encoding="utf-8"))


def git(*args):
    return subprocess.check_output(["git", *args], cwd=ROOT, timeout=5)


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
    value = state.get(query)
    if isinstance(value, dict):
        value = value.get("evidence")
    if isinstance(value, str) and value.startswith("docs/evidence/"):
        return value
    if not re.fullmatch(r"[a-f0-9]{7,40}", query):
        raise ValueError("Use a state key or a commit prefix of at least seven characters")
    commits = state.get("cloud_cpu_continuation", {}).get("evidence_by_commit", {})
    matches = [path for commit, path in commits.items() if commit.startswith(query)]
    if len(matches) != 1:
        raise ValueError("Commit prefix must identify one continuation receipt")
    return matches[0]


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


def pending_position(first, after, ranges):
    for start, last in ranges:
        if first < start:
            return first, min(after, start)
        first = max(first, last + 1)
    return first, after


def print_source_window(path, blob, commit, first, basis, covered=()):
    lines = git("cat-file", "blob", blob).splitlines()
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
    receipt = load(state["cloud_initial_release_code_review"])
    revision = "HEAD" if current else receipt["source_commit"]
    basis = "current" if current else "baseline"
    commit, tree = git("rev-parse", revision, f"{revision}^{{tree}}").decode("ascii").splitlines()
    if not current and tree != receipt["source_tree"]:
        raise ValueError("Review baseline tree differs from the inventory receipt")
    reviewed = set()
    partial = {}
    if not separator:
        ledger = (ROOT / state["release_code_review"]).read_text(encoding="utf-8")
        reviewed = set(REVIEW_ROW.findall(ledger))
        partial = reviewed_ranges(ledger)
    matched = False
    for path, blob in review_sources(tree):
        in_directory = not separator and (scope == "." or path.startswith(scope + "/"))
        if path != scope and not in_directory:
            continue
        matched = True
        if (path, blob) in reviewed:
            continue
        if print_source_window(path, blob, commit, first, basis, partial.get((path, blob), ())):
            return
    if matched:
        print(f"No pending {basis} source for {scope}")
    else:
        raise ValueError(f"No {basis} source matches {selector}")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    mode = parser.add_mutually_exclusive_group()
    mode.add_argument("--package", metavar="E01", help="Locate one work package and its dependencies")
    mode.add_argument("--packages", action="store_true", help="List work package IDs and titles")
    mode.add_argument("--evidence", metavar="KEY", help="Locate one receipt by state key or commit prefix")
    mode.add_argument("--review-next", metavar="PATH[:LINE]", nargs="?", const=".",
                      help="Read one pending baseline source window or revisit an exact file and line")
    mode.add_argument("--review-current", metavar="PATH[:LINE]", nargs="?", const=".",
                      help="Read one unreviewed Git HEAD source window or revisit an exact file and line")
    args = parser.parse_args()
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

        state = load(STATE)
        current = args.review_current is not None
        if current or args.review_next is not None:
            selector = args.review_current if current else args.review_next
            print_review_source(state, selector, current=current)
            return
        if args.evidence:
            path = find_evidence(state, args.evidence)
            if not (ROOT / path).is_file():
                raise ValueError("The selected evidence file is missing")
            print(path)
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
        print("Targeted lookup  --packages, --package E01, --evidence KEY, --review-next PATH, --review-current PATH")
    except (KeyError, OSError, ValueError, subprocess.SubprocessError) as error:
        parser.exit(1, f"FlitzFS context lookup failed: {error}\n")


if __name__ == "__main__":
    main()
