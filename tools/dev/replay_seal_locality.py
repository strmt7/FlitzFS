#!/usr/bin/env python3
"""Run and score the fixed E05 paired-locality matrix in an owned work directory."""

import argparse
from dataclasses import dataclass
from hashlib import sha256
from itertools import product
import json
from pathlib import Path
import re
import subprocess
import time

ROOT = Path(__file__).resolve().parents[2]
RECEIPT = ROOT / "docs/evidence/cloud-paired-seal-locality-2026-12-05.json"
PASS = b"PASS selected_cpu_exact=1 retained_cpu_exact=1 independent_reopen_writes=0\n"
phases = 8
allocation_unit = 65536
positions = list(range(phases + 1))


def require(condition, message):
    if not condition:
        raise ValueError(message)


def fields(line):
    """Return the integer counters in a profile line."""
    return {key: int(value) for key, value in re.findall(r"(\w+)=(\d+)(?: |$)", line)}


@dataclass
class Arm:
    archive_digest: str
    baseline: dict
    selected: list
    edits: list
    price: dict
    offer: dict
    provider: dict
    seal_peak: int
    final_digests: list

    @classmethod
    def read(cls, path, position):
        """Parse one log at its specified seal position and require exact recovery."""
        raw = path.read_bytes()
        parsed = {}
        baseline, offers, totals, final_digests = [], [], [], []
        selected, edits = [], []
        seal_peak = 0
        active_cycle = 0
        quoted = 0
        digest_rows = 0
        for line in raw.decode().splitlines():
            if line.startswith("lifetime_baseline "):
                baseline.append(fields(line))
            elif line.startswith("lifetime_cycle "):
                active_cycle = fields(line)["index"]
            elif line.startswith("lifetime_selected "):
                selected.append(fields(line))
            elif line.startswith("edit_locality "):
                edits.append(fields(line))
            elif line.startswith("dense_seal_footprint "):
                require(position == active_cycle, (path, position, active_cycle))
                parsed = fields(line)
                quoted += 1
            elif line.startswith("scheduled_seal "):
                offers.append(fields(line))
            elif line.startswith(("lifetime_quiet_settlement ", "quiescent_settlement ")):
                seal_peak = max(seal_peak,fields(line).get("maximum_file_bytes",0))
            elif line.startswith("lifetime_provider "):
                totals.append(fields(line))
            elif line.startswith("lifetime_edited_file_digest="):
                final_digests = line.split("=", 1)[1].split(",")
                digest_rows += 1
        require(raw.endswith(PASS) or raw.endswith(PASS.replace(b"\n", b"\r\n")), path)
        require(digest_rows == 1, path)
        require(quoted == (0 if position == "mirror" else 1), path)
        require(len(baseline)==len(totals)==1 and len(selected)==len(edits)==phases, path)
        require([row["cycle"] for row in selected] == list(range(1, phases + 1)), path)
        require([row["cycle"] for row in edits] == list(range(1, phases + 1)), path)
        require(len(final_digests)==4 and all(re.fullmatch("[0-9a-f]{64}",d) for d in final_digests), path)
        require(totals[0]["cycles"]==phases and totals[0]["file_bytes"]==selected[-1]["file_bytes"], path)
        if position!="mirror":
            require(len(offers)==1 and parsed, (path, parsed, offers))
            require(not any(parsed[k] for k in ("read_bytes","written_bytes","fences")), path)
            admissible=bool(parsed["available"] and parsed.get("staging_file_bound") and parsed.get("funded"))
            require(admissible==bool(offers[0]["offered"]), path)
        else:
            require(not parsed and not offers and not any(e["sealed"] for e in selected), path)
        return cls(sha256(raw).hexdigest(),baseline[0],selected,edits,parsed,offers[0] if offers else {},
                   totals[0],seal_peak,final_digests)

    @property
    def charge(self):
        """Return occupied bytes summed over the eight settled samples."""
        return sum(sample["file_bytes"] for sample in self.selected)

    @property
    def final(self):
        """Return terminal settled backing-file length in bytes."""
        return self.provider["file_bytes"]

    @property
    def geometry_margin(self):
        """Return the estimated steady-state allocation reduction in bytes."""
        return self.price.get("current_fully_packed",0)-self.price.get("sealed_with_advice_fully_packed_bound",0)


def read_cases(work, partition, design):
    """Return validated arms; reject traces not sharing input, prefixes or final contents."""
    data={}
    for project, unit, timing, order in product(design[partition],design["failure_units"],design["schedules"],design["orders"]):
        key=(project,unit,timing,order)
        name=f"{project}.{unit}.{timing}.{order}"
        data[key]={p:Arm.read(work/partition/f"{name}.{p}.log",p) for p in ("mirror",*positions)}
        base=data[key]["mirror"]
        writes=design["schedules"][timing]
        require([e["committed_input"] for e in base.edits]==[count*3119 for count in writes], key)
        masks=[e["edited_member_mask"] for e in base.edits]
        active_pairs = [3, 12] * (sum(n > 0 for n in writes) // 2)
        if order == "clustered-pairs":
            active_pairs.sort()
        expected_masks = iter(active_pairs)
        require(masks == [next(expected_masks) if count else 0 for count in writes], key)
        require([e["files"] for e in base.edits]==[2 if n else 0 for n in writes], key)
        for p in positions:
            candidate=data[key][p]
            require(candidate.final_digests==base.final_digests, (key,p))
            for b,c in zip(base.edits,candidate.edits,strict=True):
                for field in ("files","extents","committed_input","edited_member_mask"):
                    require(b[field]==c[field], (key,p,field))
            if p:
                require(candidate.baseline==base.baseline, (key,p))
                require(candidate.selected[:p-1]==base.selected[:p-1], (key,p))
            if candidate.price["available"]:
                quote_eof=base.baseline["file_bytes"] if p==0 else base.selected[p-1]["file_bytes"]
                require(quote_eof==candidate.price["current_file"], (key,p,quote_eof,candidate.price["current_file"]))

    for project, unit, timing in product(design[partition],design["failure_units"],design["schedules"]):
        cluster=data[project,unit,timing,"clustered-pairs"]["mirror"]
        alternate=data[project,unit,timing,"alternating-pairs"]["mirror"]
        require(cluster.final_digests==alternate.final_digests, (project,unit,timing))

    return data

def offer_at(arms,policy):
    """Return the earliest affordable position accepted by a causal rule, or mirror."""
    mirror=arms["mirror"]
    for p in positions:
        offer=arms[p]
        if not offer.offer["offered"]:
            continue
        if policy["kind"]=="funded":
            return p
        if policy["kind"]=="quiet":
            if p and not mirror.edits[p-1]["committed_input"]:
                return p
            continue
        if p<policy["minimum_reopens"]:
            continue
        observed_files=[mirror.baseline["file_bytes"]]+[s["file_bytes"] for s in mirror.selected[:p]]
        intervals=observed_files[-3:]
        growth=max((max(0,after-before) for before,after in zip(intervals,intervals[1:])), default=0)
        repeated=0
        if p>=2:
            repeated=int(bool(mirror.edits[p-1]["edited_member_mask"] & mirror.edits[p-2]["edited_member_mask"]))
        recent=mirror.edits[max(0,p-2):p]
        churn=max((e["obsolete_bytes"] for e in recent if e["committed_input"]),default=0)
        threshold=(policy["minimum_units"]*allocation_unit+growth*policy["growth_weight"]+
                   churn*(policy["churn_weight"]+repeated*policy["repeat_weight"]))
        if offer.price.get("sealed_with_advice_fully_packed_bound") and offer.geometry_margin>=threshold:
            return p
    return "mirror"

def oracle(arms):
    """Return the best observed arm; this comparator may use future measurements."""
    return min(arms,key=lambda position:(arms[position].charge,arms[position].final,
                                         arms[position].provider["written_bytes"]))

def choose(arms,policy):
    """Return the arm selected by the named policy."""
    if policy["kind"]=="oracle":
        return oracle(arms)
    if policy["kind"]=="mirror":
        return "mirror"
    return offer_at(arms,policy)

def evaluate(data, policy):
    """Return per-case measured deltas and regret relative to the offline best."""
    def row(key,arms):
        position=choose(arms,policy)
        arm=arms[position]
        base=arms["mirror"]
        ideal=arms[oracle(arms)]
        return {
            "dataset":key[0],"failure_unit":key[1],"schedule":key[2],"order":key[3],
            "position":position,"published":arm.offer.get("published",0),
            "sampled_eof_delta":arm.charge-base.charge,"terminal_eof_delta":arm.final-base.final,
            "read_delta":arm.provider["read_bytes"]-base.provider["read_bytes"],
            "write_delta":arm.provider["written_bytes"]-base.provider["written_bytes"],
            "fence_delta":arm.provider["fences"]-base.provider["fences"],
            "sampled_eof_regret":arm.charge-ideal.charge,
            "seal_peak_if_reported":arm.seal_peak,
        }
    return [row(key,arms) for key,arms in data.items()]

def score(rows):
    """Return objectives in fixed lexicographic order for policy fitting."""
    return tuple(sum(r[key] for r in rows) for key in ("sampled_eof_regret","terminal_eof_delta","write_delta"))

def grid(uses_locality):
    """Yield the preregistered bounded policy configurations."""
    for delay, margin, grow, churn, repeat in product((0,1,2,4),(1,2),(0,1,2),(0,1),(1,2) if uses_locality else (0,)):
        yield {"kind":"bounded","minimum_reopens":delay,"minimum_units":margin,"growth_weight":grow,
               "churn_weight":churn,"repeat_weight":repeat}

def rank(data, policy):
    """Return training objectives with deterministic simplicity tie-breakers."""
    rows=evaluate(data, policy)
    # Prefer fewer dependencies and smaller delays only after matching the measured objectives.
    return (score(rows),policy["repeat_weight"],policy["churn_weight"],policy["growth_weight"],policy["minimum_reopens"],policy["minimum_units"])


def fit(data):
    """Select both rules using only training arms and a fixed grid."""
    return {
        "funding": {"kind": "funded"},
        "quiet": {"kind": "quiet"},
        "mirror": {"kind": "mirror"},
        "oracle": {"kind": "oracle"},
        "without_locality": min(grid(False), key=lambda policy: rank(data, policy)),
        "with_locality": min(grid(True), key=lambda policy: rank(data, policy)),
    }


def digest_manifest(data):
    """Bind the ordered case/arm logs to this exact evaluation."""
    return sha256("".join(arm.archive_digest for arms in data.values() for arm in arms.values()).encode()).hexdigest()


def report(data, shelf):
    """Return the six policy comparisons and ordered digest of all input logs."""
    result = {"policy": shelf, "cases": len(data), "arms": sum(map(len, data.values())), "policies": {},
              "windows": phases, "release_scope": "CPU memory model. Time is represented by equal settled samples."}
    for name, policy in shelf.items():
        rows = evaluate(data, policy)
        result["policies"][name] = {"scores": score(rows), "measured_rows": rows}
    result["digest_manifest"] = digest_manifest(data)
    return result


def read_json(path):
    """Read a UTF-8 JSON receipt or binding."""
    return json.loads(path.read_text(encoding="utf-8"))


def bind_json(path, value):
    """Exclusively create an identity record or verify its unchanged contents."""
    if path.exists():
        require(read_json(path) == value, f"Existing binding differs: {path}")
    else:
        with path.open("x", encoding="utf-8") as stream:
            json.dump(value, stream, indent=2)
            stream.write("\n")


def run_partition(work, partition, design, profile, fixtures):
    """Verify executable and fixtures, then run only missing arms sequentially."""
    profile = profile.resolve(strict=True)
    fixture_paths = {dataset: (fixtures / f"{dataset}.flstree").resolve(strict=True)
                     for dataset in design[partition]}
    for dataset, path in fixture_paths.items():
        with path.open("rb") as stream:
            raw = stream.read(2 * 1024 * 1024 + 1)
        require(len(raw) <= 2 * 1024 * 1024 and sha256(raw).hexdigest() == design["datasets"][dataset]["fixture_sha256"],
                f"Fixture differs: {path}")
    if not (work / "profile-binding.json").exists():
        require(not any((work / name).exists() for name in ("training", "holdout", "frozen-policy.json")),
                "Pre-existing replay outputs have no profile binding")
    bind_json(work / "profile-binding.json", {"executable_sha256": sha256(profile.read_bytes()).hexdigest(), "design": design})
    if partition == "holdout":
        frozen = read_json(work / "frozen-policy.json")
        data = read_cases(work, "training", design)
        require(frozen == {"training_digest_manifest": digest_manifest(data), "policy": fit(data)}, "Training binding differs")
    execution = work / partition
    execution.mkdir(exist_ok=True)
    started = time.monotonic()
    for dataset, unit, schedule, order in product(design[partition], design["failure_units"], design["schedules"], design["orders"]):
        row = design["datasets"][dataset]
        targets = [file["path"] for file in row["targets_in_pair_order"]]
        counts = ",".join(map(str, design["schedules"][schedule]))
        for position in ("mirror", *positions):
            log = execution / f"{dataset}.{unit}.{schedule}.{order}.{position}.log"
            if not log.exists():
                mode = "independent" if position == "mirror" else f"independent-memory-seal-at-{position}"
                arguments = [profile, fixture_paths[dataset], targets[0], str(unit), mode, "", counts, str(phases), order, *targets[1:]]
                with log.open("xb") as stream:
                    subprocess.run(arguments, stdout=stream, stderr=subprocess.STDOUT, timeout=95, check=True)
            Arm.read(log, position)
        print(f"{dataset} {unit} {schedule} {order}: {len(positions) + 1} arms verified ({time.monotonic() - started:.1f}s)", flush=True)


def evaluate_partition(work, partition, design):
    """Freeze a training policy or evaluate the holdout without refitting it."""
    require(read_json(work / "profile-binding.json")["design"] == design, "Replay design differs")
    training = read_cases(work, "training", design)
    binding = {"training_digest_manifest": digest_manifest(training), "policy": fit(training)}
    if partition == "training":
        bind_json(work / "frozen-policy.json", binding)
        data = training
    else:
        require(read_json(work / "frozen-policy.json") == binding, "Training binding differs")
        data = read_cases(work, partition, design)
    result = report(data, binding["policy"])
    # JSON round-trip normalizes score tuples to arrays for verified reruns.
    bind_json(work / f"{partition}-policy-results.json", json.loads(json.dumps(result)))
    for name, row in result["policies"].items():
        print(name, row["scores"])


def main():
    """Parse the fixed-replay CLI and return a nonzero status on refusal."""
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("action", choices=("run", "evaluate"))
    parser.add_argument("partition", choices=("training", "holdout"))
    parser.add_argument("work", type=Path, help="owned replay directory")
    parser.add_argument("--profile", type=Path, help="built flitzfs_dense_rewrite_profile executable")
    parser.add_argument("--fixtures", type=Path, help="directory containing the exact .flstree fixtures")
    args = parser.parse_args()
    try:
        design = read_json(RECEIPT)["design"]
        if args.action == "run":
            require(args.profile is not None and args.fixtures is not None, "run requires --profile and --fixtures")
            args.work.mkdir(exist_ok=True)
            run_partition(args.work, args.partition, design, args.profile, args.fixtures)
        else:
            evaluate_partition(args.work, args.partition, design)
    except (OSError, ValueError, KeyError, subprocess.SubprocessError) as error:
        parser.exit(1, f"Replay refused: {error}\n")


if __name__ == "__main__":
    main()
