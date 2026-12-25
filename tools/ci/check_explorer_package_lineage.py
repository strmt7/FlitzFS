#!/usr/bin/env python3
"""Qualify selection and CPU recovery across two independently built Explorer sources."""

import argparse
from dataclasses import dataclass
import json
import os
from pathlib import Path
import tempfile

from bind_installed_amd_package import bounded_file, unique_object
from check_explorer_app import (
    APP, RECOVERY, RECOVERY_FIXTURES, TOOLS, WINFSP, capture_explorer_bundle,
    capture_stage, check_bundled_recovery, checkout_binding, digest,
    materialize_explorer_bundle, owned_directory, require, retire_explorer_bundle,
    run_case, write_new,
)
from volume_app_notices import EXPLORER_NOTICE_NAMES
from historical_codec_build import stage_explorer

# First source-bound recovery-inclusive profile, before the Credits menu and
# notice inventory. This historical development bundle is not redistributable.
HISTORICAL_COMMIT = "9340058d684446b522114b3ff133350e9b8a3b3c"
HISTORICAL_TREE = "c5e809ece35ab264a718c724d9ca8e01cc7625f5"


@dataclass(frozen=True)
class Package:
    """Captured source, manifest, component bytes, SDK receipt and fixture generator."""

    source: dict
    manifest: bytes
    payloads: dict
    provenance: bytes
    generator: Path
    generator_sha256: str


def capture_package(root, commit, provenance_path, *, require_notices):
    """Read the exact checkout's fresh default Explorer build and SDK receipt."""
    root = owned_directory(root.absolute()).resolve(strict=True)
    source = checkout_binding(root, commit)
    build = owned_directory(root / "build-explorer")
    provenance = bounded_file(provenance_path, 64 * 1024)
    manifest, payloads = capture_stage(build, provenance, source, require_notices=require_notices,
                                       source_root=root)
    generator = build / "Release" / RECOVERY_FIXTURES
    generator_sha256 = digest(bounded_file(generator, 32 * 1024**2))
    return Package(source, manifest, payloads, provenance, generator, generator_sha256)


def check_lineage_inputs(prior, current):
    """Require distinct sources and helpers but one pinned SDK payload inventory."""
    require(prior.source["commit"] != current.source["commit"] and prior.source["tree"] != current.source["tree"],
            "Package lineage requires distinct source commits and trees")
    require(prior.payloads[APP] != current.payloads[APP], "Package lineage requires distinct helper bytes")
    require(prior.payloads[WINFSP] == current.payloads[WINFSP], "Package lineage requires the same WinFsp runtime")
    old_sdk, new_sdk = (json.loads(package.provenance, object_pairs_hook=unique_object) for package in (prior, current))
    require(old_sdk["dependency"] == new_sdk["dependency"]
            and sorted(old_sdk["payloads"], key=lambda row: row["path"]) ==
                sorted(new_sdk["payloads"], key=lambda row: row["path"]),
            "Package lineage requires identical SDK material inputs")
    old_manifest, new_manifest = (json.loads(package.manifest, object_pairs_hook=unique_object)
                                  for package in (prior, current))
    require("notices" not in old_manifest and "notices" in new_manifest,
            "Expected the historical and current notice profiles")


def package_identity(package):
    """Return the exact source and byte identities without retaining executables."""
    return dict(source=package.source, bundle_sha256=digest(package.manifest),
                sdk_provenance_sha256=digest(package.provenance),
                application_sha256=digest(package.payloads[APP]),
                recovery_sha256=digest(package.payloads[RECOVERY]),
                winfsp_sha256=digest(package.payloads[WINFSP]), fixture_generator_sha256=package.generator_sha256)


def check_selection(owned, evidence, prior, current):
    """Select, roll back, reselect and retire only fixture-owned version directories."""
    check_lineage_inputs(prior, current)
    old_dir = materialize_explorer_bundle(owned, "Historical Explorer helper", prior.manifest,
                                          prior.payloads, prior.source)
    new_dir = materialize_explorer_bundle(owned, "Current Explorer helper", current.manifest,
                                          current.payloads, current.source)
    unrelated = owned / "User data"
    unrelated.mkdir()
    sentinel = unrelated / "unrelated-volume.flfs"
    retained = b"independent version-lineage data fixture\n"
    write_new(sentinel, retained)
    partial = owned / "Incomplete current package"
    partial.mkdir()
    write_new(partial / APP, current.payloads[APP])
    try:
        capture_explorer_bundle(partial, current.source)
    except FileNotFoundError:
        pass
    else:
        raise RuntimeError("Incomplete package was accepted for selection")

    def select(label, directory, package):
        manifest, _, payloads = capture_explorer_bundle(directory, package.source)
        require(manifest == package.manifest and payloads == package.payloads,
                f"Selected package differs from its captured version: {label}")
        return dict(run_case(evidence, label, owned, directory / APP, ["--check-installation"], 0),
                    source_commit=package.source["commit"], application_sha256=digest(payloads[APP]))

    cases = [select("historical selection", old_dir, prior), select("current selection", new_dir, current),
             select("historical rollback", old_dir, prior), select("current reselection", new_dir, current)]
    retire_explorer_bundle(owned, new_dir.name, current.manifest, current.payloads, current.source)
    cases.append(select("historical selection after current retirement", old_dir, prior))
    require(not new_dir.exists() and bounded_file(sentinel, len(retained)) == retained
            and list(partial.iterdir()) == [partial / APP]
            and bounded_file(partial / APP, 32 * 1024**2) == current.payloads[APP],
            "Package retirement changed unrelated data or incomplete copy")
    return dict(scope="explicit side-by-side development packages; no installed upgrade or rollback",
                historical=old_dir.name, current=new_dir.name, incomplete=partial.name,
                partial_refused=True, current_retired=True, historical_preserved=True,
                unrelated_sha256=digest(retained), cases=cases)


def check_cross_recovery(owned, evidence, label, writer, reader):
    """Generate one source's native fixtures and recover them with the other source's CLI."""
    work = owned / label
    work.mkdir()
    result = check_bundled_recovery(work, evidence, reader.payloads[RECOVERY], writer.generator)
    require(result["binary_sha256"] == digest(reader.payloads[RECOVERY])
            and result["fixture_generator_sha256"] == writer.generator_sha256,
            "Cross-source recovery binary or fixture generator differs")
    return dict(writer=writer.source, reader=reader.source, **result)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--historical-root", type=Path, required=True)
    parser.add_argument("--historical-sdk-provenance", type=Path, required=True)
    args = parser.parse_args()
    require(os.name == "nt", "Package lineage qualification requires Windows")
    supplier = stage_explorer(args.historical_root, verify=True)
    prior = capture_package(args.historical_root, HISTORICAL_COMMIT, args.historical_sdk_provenance,
                            require_notices=False)
    require(prior.source["tree"] == HISTORICAL_TREE, "Historical source tree differs from the frozen input")
    current = capture_package(TOOLS.parent, os.environ["GITHUB_SHA"], Path(os.environ["FLITZFS_WINFSP_PROVENANCE"]),
                              require_notices=True)
    check_lineage_inputs(prior, current)
    temporary = Path(os.environ["RUNNER_TEMP"]).resolve(strict=True)
    owned = Path(tempfile.mkdtemp(prefix="flitzfs-explorer-lineage-", dir=temporary))
    evidence = owned / "evidence"
    evidence.mkdir()
    for label, package in (("historical", prior), ("current", current)):
        write_new(evidence / f"{label}-bundle.json", package.manifest)
        write_new(evidence / f"{label}-sdk-provenance.json", package.provenance)
    notice_dir = evidence / "notices"
    notice_dir.mkdir()
    for name in EXPLORER_NOTICE_NAMES:
        write_new(notice_dir / name, current.payloads["notices/" + name])
    lifecycle = check_selection(owned, evidence, prior, current)
    recovery = [check_cross_recovery(owned, evidence, "Historical fixtures, current recovery", prior, current),
                check_cross_recovery(owned, evidence, "Current fixtures, historical recovery", current, prior)]
    require(stage_explorer(args.historical_root, verify=True) == supplier,
            "Historical safe-codec variant source changed during lineage checks")
    receipt = dict(historical=package_identity(prior), current=package_identity(current),
                   historical_codec_supplier=supplier,
                   package_lifecycle=lifecycle, cross_source_recovery=recovery)
    write_new(evidence / "explorer-package-lineage.json", (json.dumps(receipt, indent=2) + "\n").encode("utf-8"))
    print(json.dumps(receipt, sort_keys=True), flush=True)


if __name__ == "__main__":
    main()
