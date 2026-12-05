"""Validate exact adaptive transform sizing shadows for selected CPU images."""

import argparse
from collections import Counter
import hashlib
import json
from pathlib import Path

from evaluate_advice_cadence import fields, require

MODES = 18


def validate(summary, trials, dependencies):
    """Reconcile every eligible selected record and actual dependency count."""
    require(summary["exact"] == 1 and len(trials) == summary["eligible"], "incomplete transform shadow")
    require(summary["eligible"] == summary["ordinary"] + summary["bases"], "changed selected data roles")
    objects = {r["object"]: r for r in trials}
    require(len(objects) == len(trials), "duplicate transform object")
    bases = {r["object"] for r in trials if r["base"]}
    require(len(bases) == summary["bases"], "selected base inventory changed")
    owners = {(r["inode"], r["block"]) for r in trials if not r["base"]}
    require(len(owners) == summary["ordinary"], "duplicate ordinary extent owner")
    require(len({r["object"] for r in dependencies}) == len(dependencies), "duplicate grouped member")
    require(all(r["base"] in bases and r["object"] not in objects for r in dependencies),
            "grouped dependency missing from exact selected inventory")
    for r in dependencies:
        owner = r["inode"], r["block"]
        require(owner not in owners, "duplicate selected extent owner")
        owners.add(owner)
    require(summary["image"] >= summary["existing_image"] >= summary["byte_image"] >=
            summary["global_image"] >= summary["shadow_image"], "complete protected price regressed")
    for r in trials:
        require(r["original"] >= r["existing"] >= r["shadow"] and r["existing"] >= r["byte_best"] and
                r["existing"] >= r["bit_best"], "selected record charge regressed")
        require(r["shadow"] == min(r[k] for k in ("byte_best", "bit_best", "local_best", "existing")),
                "candidate selection is not the smallest admitted shadow")
        require(r["examined"] in (0, MODES), "partial global mode inventory")
        for j, field in enumerate(("byte_best", "bit_best")):
            charges = [r[f"w{k}"] for k in range(j*9, (j+1)*9) if r[f"w{k}"]]
            require(r[field] == min([r["existing"], *charges]), "global candidate charge differs")
        if not r["baseline_evaluated"]:
            require(r["original"] == r["existing"] == r["shadow"], "incomplete baseline authorized a candidate")
    for key, field in (("original_charge", "original"), ("existing_charge", "existing"),
                       ("shadow_charge", "shadow"), ("trials", "examined"), ("local_trials", "local_trials"),
                       ("bit_wins", "bits"), ("local_wins", "local")):
        require(summary[key] == sum(r[field] for r in trials), "transform totals differ")
    require(summary["existing_wins"] == sum(r["original"] > r["existing"] for r in trials) and
            summary["transform_wins"] == sum(r["existing"] > r["shadow"] for r in trials),
            "record win counts differ")


def read_arms(path, named):
    """Read exact numerical selection or independent/grouped named arm receipts."""
    raw = path.read_bytes()
    lines = raw.decode("utf-8").splitlines()
    if not named:
        original = b"".join(l for l in raw.splitlines(keepends=True)
                            if l.startswith((b"numeric_scale ", b"numeric_scale_profile ")))
        require(original == path.with_suffix(".baseline").read_bytes(), "transform changed numerical selection")
    else:
        require(any(l.startswith("named_transform_complete retained_exact=1 selected_exact=1 ")
                    for l in lines), "named selected/retained verification absent")
    arms = []
    trials, deps, files = [], [], {}
    scope = None
    for line in lines:
        if line.startswith("named_transform "):
            require(scope is None and not trials, "overlapping named arms")
            scope = fields(line)
        elif line.startswith("named_transform_file "):
            row = fields(line)
            require(row["inode"] not in files, "duplicate named inode")
            files[row["inode"]] = row["path"]
        elif line.startswith("transform_trial "):
            trials.append(fields(line))
        elif line.startswith("transform_dependency "):
            deps.append(fields(line))
        elif line.startswith("transform_shadow "):
            summary = fields(line)
            validate(summary, trials, deps)
            if named:
                require(scope and scope["image"] == summary["image"] and scope["bases"] == summary["bases"] and
                        scope["members"] == len(deps) and scope["files"] == len(files),
                        "named selected image inventory differs")
                require(all(r["inode"] in files for r in trials if not r["base"]) and
                        all(r["inode"] in files for r in deps), "named extent owner is absent")
            arms.append(dict(scope=scope, summary=summary, trials=trials, dependencies=deps, files=files))
            scope = None; trials, deps, files = [], [], {}
    require(len(arms) == (2 if named else 1) and not trials and scope is None, "incomplete transform arm inventory")
    if named:
        require([a["scope"]["arm"] for a in arms] == ["independent", "grouped"], "named arm order changed")
    else:
        selected = fields(next(l for l in lines if l.startswith("numeric_scale_profile ")))
        require(selected["grouped"] == arms[0]["summary"]["image"] and
                selected["bases"] == arms[0]["summary"]["bases"] and
                selected["members"] == len(arms[0]["dependencies"]), "numeric selected inventory changed")
    return dict(name=path.name, sha256=hashlib.sha256(raw).hexdigest(), arms=arms)


def evaluate(numeric, named):
    """Return per-record exact charges and signed complete-image gains."""
    reports = [read_arms(p, False) for p in sorted(numeric.glob("*.log"))]
    require(len(reports) == 12, "numeric shadow matrix incomplete")
    reports += [read_arms(p, True) for p in sorted(named.glob("*.log"))]
    require(len(reports) == 20, "named shadow matrix incomplete")
    totals = Counter()
    for report in reports:
        for a in report["arms"]:
            s = a["summary"]
            totals.update({k: s[k] for k in ("eligible", "bases", "ordinary", "trials", "local_trials",
                                             "refused", "existing_wins", "transform_wins", "bit_wins", "local_wins")})
            for k, before, after in (("existing_saved", "image", "existing_image"),
                                      ("byte_saved", "existing_image", "byte_image"),
                                      ("bit_saved", "byte_image", "global_image"),
                                      ("local_saved", "global_image", "shadow_image")):
                totals[k] += s[before] - s[after]
    return dict(schema=1, totals=totals, reports=reports)


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("numeric", type=Path)
    p.add_argument("named", type=Path)
    args = p.parse_args()
    print(json.dumps(evaluate(args.numeric, args.named), indent=2))


if __name__ == "__main__":
    main()
