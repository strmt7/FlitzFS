#!/usr/bin/env python3
"""Find the current FlitzFS plan and evidence without printing the ledgers."""

import argparse
import json
from pathlib import Path
import re
import subprocess


ROOT = Path(__file__).resolve().parents[2]
STATE = "docs/DEVELOPMENT_STATE.json"
PLAN = "docs/DEVELOPMENT_PLAN.json"


def load(path):
    return json.loads((ROOT / path).read_text(encoding="utf-8"))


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


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    mode = parser.add_mutually_exclusive_group()
    mode.add_argument("--package", metavar="E01", help="Locate one work package and its dependencies")
    mode.add_argument("--packages", action="store_true", help="List work package IDs and titles")
    mode.add_argument("--evidence", metavar="KEY", help="Locate one receipt by state key or commit prefix")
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
        if args.evidence:
            path = find_evidence(state, args.evidence)
            if not (ROOT / path).is_file():
                raise ValueError("The selected evidence file is missing")
            print(path)
            return

        head = subprocess.check_output(["git", "rev-parse", "--short", "HEAD"],
                                       cwd=ROOT, text=True, timeout=5).strip()
        print(f"FlitzFS {head} | {state['goal_status']} | ledger updated {state['updated']}")
        print("Working rules  AGENTS.md")
        print(f"Cloud handoff  {state['cloud_handoff']}")
        print(f"Product overview  {state['assessment']}")
        print(f"Source review  {state['source_and_portability_review']}")
        if handoff := state.get("cpu_continuation_plan"):
            print(f"CPU implementation plan  {handoff}")
        print(f"Release gates  {state['release_execution_plan']}#current-gate-ledger")
        print("Component contracts  docs/reference/README.md")
        print("Targeted lookup  --packages, --package E01, --evidence KEY")
    except (KeyError, OSError, ValueError, subprocess.SubprocessError) as error:
        parser.exit(1, f"FlitzFS context lookup failed: {error}\n")


if __name__ == "__main__":
    main()
