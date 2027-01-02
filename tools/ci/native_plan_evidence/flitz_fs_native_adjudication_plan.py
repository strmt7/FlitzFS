"""FS exact sixteen-slot ordinary native workflow plan, prospective data-only.

The expected plan is derived from independently authenticated exact current
source configuration, observed plan matrix, event, and workflow run authority.
The old source/config pins describe the audited current snapshot, not an actual
new candidate workflow. The hosted collector/entry remains hard-unbound.
"""
import hashlib
import json

import flitz_workflow_evidence_gate as gate

WORKFLOW = ".github/workflows/flitz-coverage.yml"
CONFIG_PATH = "tools/ci/flitz_coverage_config.json"
AUDITED_HEAD = '7a5d3718c392515f6c6033d1cc8263276c7de47f'
AUDITED_TREE = 'f14dead9b224ecfcae5a849082bc600ad9cb20b7'
AUDITED_CONFIG_PIN = [6672, "2e93ec46263be204ee36e8a7ee1a508927d236cabf826284a238d76b0ca00d6f",
                      "6ec1163f858562bfbc7f64d3d40b1ee4772c81b0",
                      "b946ab9c7bfe6dee38f0334810696291904260f11859789a712ebee7c6cf8b94"]
AUDITED_WORKFLOW_PIN = [401317, '62b17032c7adc31a64e017324fd8694d16c7de026fe506d8cb4f0a149590b95b', 'e423a5a011669fa4ca7a2548ff193b6f829351f3', 'f699a2387858c1c04b233378f50fc1adfb210daef0fab1d5ff3384b392690061']
PILOT_HISTORICAL_BEFORE = "599179a48484f6a98db9bae0cac21d9ccffd1c7c"
CURRENT_LANES = {
    "linux-clean-portable-r0": ("linux", True),
    "linux-extent-regression": ("linux", True),
    "linux-native-codecs-on": ("linux", False),
    "linux-native-off": ("linux", True),
    "windows-native-off": ("win32", False),
}
ACTIVE = None


def pin_shape(pin, cap):
    return (type(pin) is list and len(pin) == 4 and type(pin[0]) is int and 0 < pin[0] <= cap
            and gate.match(gate.HEX64, pin[1]) and gate.match(gate.HEX40, pin[2])
            and gate.match(gate.HEX64, pin[3]))


def exact_config(raw, expected):
    gate.need(type(raw) is bytes and pin_shape(expected, 65536) and len(raw) == expected[0])
    gate.need(hashlib.sha256(raw).hexdigest() == expected[1])
    framed = b"blob " + str(len(raw)).encode("ascii") + b"\0" + raw
    gate.need(hashlib.sha256(framed).hexdigest() == expected[3])
    gate.need(hashlib.sha1(framed, usedforsecurity=False).hexdigest() == expected[2])

    def pairs(xs):
        result = {}
        for k, v in xs:
            gate.need(k not in result)
            result[k] = v
        return result

    def reject(_):
        raise gate.Refusal("noninteger config")

    try:
        config = json.loads(raw, object_pairs_hook=pairs, parse_float=reject, parse_constant=reject)
    except (ValueError, TypeError, RecursionError, UnicodeError) as exc:
        raise gate.Refusal("invalid config") from exc
    gate.exact(config, ("schema", "repo", "classes", "native_lanes", "python_lane"))
    gate.need(config["schema"] == "flitz-coverage-config-v1" and config["repo"] == "FlitzFS")
    lanes = config["native_lanes"]
    gate.need(type(lanes) is dict and set(lanes) == set(CURRENT_LANES))
    for lane, (platform, enabled) in CURRENT_LANES.items():
        row = lanes[lane]
        gate.need(type(row) is dict and row.get("platform") == platform and row.get("enabled") is enabled)
    return [{"lane": lane, "os": "ubuntu-26.04" if platform == "linux" else "windows-2025"}
            for lane, (platform, enabled) in sorted(CURRENT_LANES.items()) if enabled]


def exact_matrix(config_raw, config_pin, matrix_raw, matrix_pin):
    expected = exact_config(config_raw, config_pin)
    gate.need(type(matrix_raw) is bytes and 0 < len(matrix_raw) <= 4096
              and gate.match(gate.HEX64, matrix_pin) and hashlib.sha256(matrix_raw).hexdigest() == matrix_pin)
    # This is the exact compact GITHUB_OUTPUT value from the reviewed plan;
    # reject duplicate, reordered, foreign, truncated and altered matrices.
    canonical = gate.wire({"include": expected})[:-1]
    gate.need(matrix_raw == canonical)
    return tuple(row["lane"] for row in expected)


def skip_binding(event, run, workflow_pin):
    return hashlib.sha256(gate.wire({"identity": event, "workflow": WORKFLOW,
                                    "run": run, "workflowPin4": workflow_pin,
                                    "job": "windows-coff-zero-pilot",
                                    "historicalBefore": PILOT_HISTORICAL_BEFORE,
                                    "disposition": "EXPECTED_SKIP"})).hexdigest()


def derive_candidate(event, run, config_raw, config_pin, matrix_raw, matrix_pin,
                     workflow_pin, authority, skip_proof):
    event = gate.identity(event)
    gate.need(event["repo"] == "strmt7/FlitzFS" and gate.match(gate.RUN, run)
              and pin_shape(workflow_pin, 1024**2) and gate.match(gate.HEX64, authority))
    lanes = exact_matrix(config_raw, config_pin, matrix_raw, matrix_pin)
    gate.need(len(lanes) == 3 and event["before"] != PILOT_HISTORICAL_BEFORE)
    # The real event skip-proof receipt, not this hash alone, must be independently
    # authenticated from the reviewed immutable job predicate and actual event.
    gate.exact(skip_proof, ("sha256", "binding"))
    gate.need(gate.match(gate.HEX64, skip_proof["sha256"])
              and skip_proof["binding"] == skip_binding(event, run, workflow_pin))
    rows = []

    def req(job, variant, kind):
        rows.append({"workflow": WORKFLOW, "run": run, "job": job, "variant": variant,
                     "disposition": "REQUIRED", "receiptKind": kind, "expectedSkipProof": None})

    req("plan", "single", "PLAN")
    for lane in lanes:
        req("build", lane, "BUILD")
        req("upload", lane, "UPLOAD")
    req("summarize", "single", "SUMMARY")
    req("research-object-zero-baseline", "single", "STATIC_BASELINE")
    req("upload-research-object-zero-baseline", "single", "UPLOAD")
    req("commerce-aead-object-zero-baseline", "single", "STATIC_BASELINE")
    req("upload-commerce-aead-object-zero-baseline", "single", "UPLOAD")
    req("clean-generation-object-zero-baseline", "single", "STATIC_BASELINE")
    for channel in ("clean", "core"):
        req("upload-native-global-zero-supplement", channel, "UPLOAD")
    rows.append({"workflow": WORKFLOW, "run": run, "job": "windows-coff-zero-pilot",
                 "variant": "single", "disposition": "EXPECTED_SKIP", "receiptKind": None,
                 "expectedSkipProof": skip_proof["sha256"]})
    rows.sort(key=gate.role_key)
    gate.need(len(rows) == 16 and len({gate.role_key(row) for row in rows}) == 16)
    return {"schema": "flitz-workflow-exact-required-evidence-plan-v1", "identity": event,
            "authority": authority, "rows": rows}


def actual_entry():
    # Deliberately hard-unbound: official per-slot actual receipt collector,
    # current source/candidate mode and hosted stock all require separate proof.
    if ACTIVE is None:
        return 78
    return 78
