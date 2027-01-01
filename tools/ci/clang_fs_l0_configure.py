"""First-party, manual public-hosted FlitzFS L0 configuration custody only.

The same job must first qualify the exact LLVM release on six known cases, including two nested-header controls.
This step checks actual source/configuration roles, not analyzer coverage.
No product build/test/install, source upload or raw receipt publication.
"""
import hashlib
import json
import os
from pathlib import Path
import re
import shutil
import stat
import sys
import time
import types

MIB = 1024**2
GIB = 1024**3
PINS = {
    "clang_known_calibration.py": (47348, "6a4803348666bc08127d3d1cf587321fedf17b0fa090d054502bc3360362df92"),
    "prepare_hosted_tools.py": (23773, "d2eb427d71c56a30e1d477da2aa3d2796be799a6716167467150554d0833cf15"),
    "clang_sarif_observation.py": (9569, "b1be943f135e60fee3916b4050ed476176148a6221a0500ea8c46f5b8b043c09"),
    "clang_compile_admission.py": (11788, "dccbdfd5c37eb2b3ca9ae062a798a017219dbe01067303c1e2656a297a17e2cb"),
    "clang_cmake_roster.py": (8231, "420b88fa5e46dfa2a105b1864d41da58703c3deac72aeee6e8cdc2992ef4744f"),
    "clang_configuration_capture.py": (7316, "07afb6160acc3ab9a4659714babbd05051983cfa0c3367a062db915b295e0601"),
    "clang_fs_l0_profile.py": (162406, "9ebba58dd7c3b8f606c52bf9866a3db47ee20ff54ee7fb30239da95a3012c64f"),
    "clang_fs_l0_material.py": (123510, "16b9218336d80c033f2d7ecebe3096baec65afd392ff90f5d5446f71128753aa"),
    "clang_fs_l0_material_current.py": (31590, "f1d1dfda56ecc42f60f1ed2930c8cd4371df75b9ac2a06b44266bb32e6f1d355"),
    "clang_fs_l0_material_enrollment.json": (122174, "43b2e462ce30f550747933e5814118167da2f3ec2e8778f80e2157efd6aab6ba"),
    "clang_fs_l0_policy.json": (166483, "d9230cab8b266e14527cdfff834a12f35111d67600b41ac394e8748ee86455d2"),
    "clang_public_push_gate.py": (57966, "ccdfbe0d2357b4528c43a341223b43043c84ff048ea2e8498061d5b057dd9274"),
    "clang_public_push_route.py": (18676, "9adc5f39da8d8b7e91dcdfdf915810bb220eff6dc4bb61ca45f40515f51ded96"),
    "clang_public_push_route_policy.json": (247768, "962302036bd514f7485bd45b9cd41e37ac5be4f4224403da8393039d052eba30"),
}
CMAKE = (
    "https://github.com/Kitware/CMake/releases/download/v4.5.2/cmake-4.5.2-linux-x86_64.tar.gz",
    66999551, "0a00a79ae6bf9f829d9b88a9b1a770db7a5d6fc188cc18cdec698916ec9c257a",
)
PHASES = ("host", "first-party", "previous-calibration", "llvm-custody",
          "material", "tracked-source", "cmake-download", "cmake-extract", "system-tools",
          "cmake-version", "configure", "capture", "profile", "final-custody", "final-tracked-source", "receipt")
phase = "host"


def mark(value):
    global phase
    need(value in PHASES)
    phase = value


def need(ok):
    if not ok:
        raise ValueError("fixed L0 admission refusal")


def exact(path, limit, collect=False):
    need(path.is_absolute() and path.resolve(strict=True) == path and not path.is_symlink())
    fd = os.open(path, os.O_RDONLY | os.O_NOFOLLOW)
    with os.fdopen(fd, "rb") as f:
        first = os.fstat(f.fileno())
        need(stat.S_ISREG(first.st_mode) and 0 <= first.st_size <= limit)
        digest = hashlib.sha256()
        size = 0
        parts = []
        while chunk := f.read(MIB):
            size += len(chunk)
            need(size <= first.st_size)
            digest.update(chunk)
            if collect:
                parts.append(chunk)
        end = os.fstat(f.fileno())
    stamp = lambda x: (x.st_dev, x.st_ino, x.st_size, x.st_mtime_ns, x.st_ctime_ns)
    need(size == first.st_size and stamp(first) == stamp(end) == stamp(path.stat()))
    ident = {"bytes": size, "sha256": digest.hexdigest()}
    return (ident, b"".join(parts)) if collect else ident


def pin(path):
    size, digest = PINS[path.name]
    ident, raw = exact(path, size, True)
    need(ident == {"bytes": size, "sha256": digest})
    return raw


def module(path, name):
    raw = pin(path)
    obj = types.ModuleType(name)
    obj.__file__ = str(path)
    sys.modules[name] = obj
    exec(compile(raw, str(path), "exec", dont_inherit=True, optimize=0), obj.__dict__)
    return obj


def root(value):
    p = Path(value)
    need(p.is_absolute() and p != Path("/") and p.resolve(strict=True) == p
         and p.is_dir() and not p.is_symlink())
    return p


def field(name):
    value = os.environ.get(name)
    need(isinstance(value, str) and 0 < len(value) <= 4096 and "\n" not in value and "\0" not in value)
    return value


def save(path, raw):
    need(not os.path.lexists(path))
    with path.open("xb") as f:
        need(f.write(raw) == len(raw))


def json_role(path, cap):
    _, raw = exact(path, cap, True)
    return json.loads(raw.decode("utf-8"))


def retained_command(cal, previous, label, expected):
    row = json_role(previous / (label + ".receipt.json"), MIB)
    need(row == expected and row["rc"] == 0 and row["reason"] == "natural" and row["retired"] is True)
    out, raw = exact(previous / (label + ".stdout"), cal.FILE_CAP, True)
    err = exact(previous / (label + ".stderr"), cal.FILE_CAP)
    need(out == row["stdout"] and err == row["stderr"])
    return raw


def push_basis(receipt, route=None, gate=None):
    if receipt is None:
        need(route is None and gate is None)
        return None
    need(route is not None and gate is not None)
    return route.pilot_basis(receipt, gate)


EXTENDED_PARENT = "aa0683af348e2fdd15fd7657abed68c5aa2ab058"
EXTENDED_SHAPE = "f45d160134bb95eaab5b1088656f5790de3324c64b34881f20f04503d5db914a"
EXTENDED_ROSTER = (
    (".github/workflows/clang-fs-l0-configuration.yml", "GATE_INPUT"),
    ("tools/ci/clang_fs_l0_analyzer.py", "GATE_INPUT"),
    ("tools/ci/clang_fs_l0_configure.py", "GATE_INPUT"),
    ("tools/ci/clang_fs_l0_profile.py", "GATE_INPUT"),
    ("tools/ci/test_clang_fs_l0_analyzer.py", "GATE_INPUT"),
    ("tools/ci/test_clang_fs_l0_profile.py", "GATE_INPUT"),
    ("tools/ci/test_clang_public_push_gate.py", "GATE_INPUT"),
)


EXTENDED_DASHBOARD_PARENT = "d4564a8f5c00d312de0bfc2fadd919c204e63c78"
EXTENDED_DASHBOARD_SHAPE = "f45d160134bb95eaab5b1088656f5790de3324c64b34881f20f04503d5db914a"
EXTENDED_DASHBOARD_JOBS = tuple("automatic-extended-dashboard-" + str(i) for i in range(9))
EXTENDED_DASHBOARD_MERGE_JOB = "automatic-extended-dashboard-merge"
EXTENDED_DASHBOARD_ROSTER = (
    (".github/workflows/clang-fs-l0-configuration.yml", "GATE_INPUT"),
    ("tools/ci/clang_fs_l0_analyzer.py", "GATE_INPUT"),
    ("tools/ci/clang_fs_l0_configure.py", "GATE_INPUT"),
    ("tools/ci/flitz_full_configured_sarif.py", "GATE_INPUT"),
    ("tools/ci/test_clang_fs_l0_analyzer.py", "GATE_INPUT"),
    ("tools/ci/test_clang_fs_l0_profile.py", "GATE_INPUT"),
    ("tools/ci/test_clang_public_push_gate.py", "GATE_INPUT"),
    ("tools/ci/test_flitz_full_configured_sarif.py", "GATE_INPUT"),
)


RECEIPT_DASHBOARD_PARENT = "685824dc4baf45f4b8498ff7cb898df05b3e9370"
RECEIPT_DASHBOARD_SHAPE = "749723f1c6d6dbb3cf2376c7d0300ef0baf4186d3fbcab93acf4034c0850447f"
RECEIPT_DASHBOARD_JOBS = tuple("automatic-receipt-dashboard-" + str(i) for i in range(9))
RECEIPT_DASHBOARD_MERGE_JOB = "automatic-receipt-dashboard-merge"
RECEIPT_DASHBOARD_ROSTER = EXTENDED_DASHBOARD_ROSTER


RECEIPTS_PARENT = "a07b11413089189bdd28348e0a5f25beea3165e5"
RECEIPTS_SHAPE = "cd1369b9d0186f2be17fb7c26802df0c7c36ccd8dd16ac07a144715616ad03e8"
RECEIPTS_JOB = "automatic-extended-receipts-portable"
RECEIPTS_ROSTER = (
    (".github/workflows/clang-fs-l0-configuration.yml", "GATE_INPUT"),
    (".github/workflows/p0-dokan-fixed-vhd-arm64.yml", "OTHER_SELECTED"),
    (".github/workflows/p0-dokan-fixed-vhd.yml", "OTHER_SELECTED"),
    (".github/workflows/p0-fixed-carrier-detached-group.yml", "OTHER_SELECTED"),
    (".github/workflows/p0-fixed-carrier-durable-receipt-stage-c4b.yml", "OTHER_SELECTED"),
    (".github/workflows/p0-fixed-carrier-durable-receipt-stage-c4d.yml", "OTHER_SELECTED"),
    (".github/workflows/p0-fixed-carrier-output-transfer-stage-b1.yml", "OTHER_SELECTED"),
    (".github/workflows/p0-fixed-carrier-seed-export-push.yml", "OTHER_SELECTED"),
    (".github/workflows/p0-h10-local-bridge-stage-b2-arm64.yml", "OTHER_SELECTED"),
    (".github/workflows/p0-h10-local-bridge-stage-b2-x64.yml", "OTHER_SELECTED"),
    (".github/workflows/p0-h10-local-bridge-stage-c1-arm64.yml", "OTHER_SELECTED"),
    (".github/workflows/p0-h10-local-bridge-stage-c1-x64.yml", "OTHER_SELECTED"),
    (".github/workflows/p0-h10-local-bridge-stage-c2-arm64.yml", "OTHER_SELECTED"),
    (".github/workflows/p0-h10-local-bridge-stage-c2-x64.yml", "OTHER_SELECTED"),
    (".github/workflows/p0-h10-local-bridge-stage-c3-arm64.yml", "OTHER_SELECTED"),
    (".github/workflows/p0-h10-local-bridge-stage-c3-x64.yml", "OTHER_SELECTED"),
    (".github/workflows/p0-h10-local-bridge-stage-c4c-arm64.yml", "OTHER_SELECTED"),
    (".github/workflows/p0-h10-local-bridge-stage-c4c-x64.yml", "OTHER_SELECTED"),
    ("CMakeLists.txt", "MATERIAL"),
    ("tools/ci/build_windows_h10_local_bridge_stage_b2.ps1", "OTHER_SELECTED"),
    ("tools/ci/build_windows_h10_local_bridge_stage_c1.ps1", "OTHER_SELECTED"),
    ("tools/ci/build_windows_h10_local_bridge_stage_c2.ps1", "OTHER_SELECTED"),
    ("tools/ci/build_windows_h10_local_bridge_stage_c3.ps1", "OTHER_SELECTED"),
    ("tools/ci/build_windows_h10_local_bridge_stage_c4c.ps1", "OTHER_SELECTED"),
    ("tools/ci/clang_fs_l0_analyzer.py", "GATE_INPUT"),
    ("tools/ci/clang_fs_l0_configure.py", "GATE_INPUT"),
    ("tools/ci/clang_fs_l0_profile.py", "GATE_INPUT"),
    ("tools/ci/qualify_hosted_durable_receipt_stage_c4b.py", "OTHER_SELECTED"),
    ("tools/ci/qualify_hosted_output_transfer_stage_b1.py", "OTHER_SELECTED"),
    ("tools/ci/qualify_hosted_protected_witness_stage_c4d.py", "OTHER_SELECTED"),
    ("tools/ci/test_clang_fs_l0_analyzer.py", "GATE_INPUT"),
    ("tools/ci/test_clang_fs_l0_profile.py", "GATE_INPUT"),
    ("tools/ci/test_clang_public_push_gate.py", "GATE_INPUT"),
)


def receipts_selection(job, event, receipt):
    """Distinct one-shot current C19 receipt-control configuration only."""
    need(job == RECEIPTS_JOB and event == "push" and type(receipt) is dict)
    row = receipt.get("result")
    need(type(row) is dict and row.get("subject") == "CURRENT_NATIVE_ROUTE_ONLY"
         and row.get("decision") == "PILOT" and row.get("before") == RECEIPTS_PARENT
         and row.get("shape_changed") is False
         and row.get("before_shape_sha256") == row.get("current_shape_sha256") == RECEIPTS_SHAPE
         and type(row.get("changed")) is int and type(row.get("selected")) is int
         and type(row.get("docs")) is int and row["changed"] == row["selected"] == len(RECEIPTS_ROSTER)
         and row["docs"] == 0 and row.get("roster") == [list(pair) for pair in RECEIPTS_ROSTER])
    return "extended-receipts"


def extended_dashboard_job(job):
    return job in EXTENDED_DASHBOARD_JOBS or job == EXTENDED_DASHBOARD_MERGE_JOB


def extended_dashboard_selection(job, event, receipt):
    """The distinct fixed nine-shard and merge configuration mode."""
    need(extended_dashboard_job(job) and event == "push" and type(receipt) is dict)
    row = receipt.get("result")
    need(type(row) is dict and row.get("subject") == "CURRENT_NATIVE_ROUTE_ONLY"
         and row.get("decision") == "PILOT" and row.get("before") == EXTENDED_DASHBOARD_PARENT
         and row.get("shape_changed") is False
         and row.get("before_shape_sha256") == row.get("current_shape_sha256") == EXTENDED_DASHBOARD_SHAPE
         and type(row.get("changed")) is int and type(row.get("selected")) is int
         and type(row.get("docs")) is int and row["changed"] == row["selected"] == len(EXTENDED_DASHBOARD_ROSTER)
         and row["docs"] == 0 and row.get("roster") == [list(pair) for pair in EXTENDED_DASHBOARD_ROSTER])
    return True


def receipt_dashboard_job(job):
    return job in RECEIPT_DASHBOARD_JOBS or job == RECEIPT_DASHBOARD_MERGE_JOB


def receipt_dashboard_selection(job, event, receipt):
    """Distinct current receipts172 fixed nine-shard and merge configuration."""
    need(receipt_dashboard_job(job) and event == "push" and type(receipt) is dict)
    row = receipt.get("result")
    need(type(row) is dict and row.get("subject") == "CURRENT_NATIVE_ROUTE_ONLY"
         and row.get("decision") == "PILOT" and row.get("before") == RECEIPT_DASHBOARD_PARENT
         and row.get("shape_changed") is False
         and row.get("before_shape_sha256") == row.get("current_shape_sha256") == RECEIPT_DASHBOARD_SHAPE
         and type(row.get("changed")) is int and type(row.get("selected")) is int
         and type(row.get("docs")) is int and row["changed"] == row["selected"] == len(RECEIPT_DASHBOARD_ROSTER)
         and row["docs"] == 0 and row.get("roster") == [list(pair) for pair in RECEIPT_DASHBOARD_ROSTER])
    return "extended-receipts"


def extended_selection(mode, job, event, receipt):
    """Only the fixed separate extended jobs may select the wider graph."""
    need(type(mode) is str and mode in ("baseline", "extended-portable", "extended-dashboard", "extended-receipts", "receipt-dashboard"))
    if mode == "baseline":
        need(job not in ("automatic-extended-portable", RECEIPTS_JOB) and not extended_dashboard_job(job)
             and not receipt_dashboard_job(job))
        return False
    if mode == "receipt-dashboard":
        return receipt_dashboard_selection(job, event, receipt)
    if mode == "extended-receipts":
        return receipts_selection(job, event, receipt)
    if mode == "extended-dashboard":
        return extended_dashboard_selection(job, event, receipt)
    need(job == "automatic-extended-portable" and event == "push" and type(receipt) is dict)
    row = receipt.get("result")
    need(type(row) is dict and row.get("subject") == "CURRENT_NATIVE_ROUTE_ONLY"
         and row.get("decision") == "PILOT" and row.get("before") == EXTENDED_PARENT
         and row.get("shape_changed") is False
         and row.get("before_shape_sha256") == row.get("current_shape_sha256") == EXTENDED_SHAPE
         and type(row.get("changed")) is int and type(row.get("selected")) is int
         and type(row.get("docs")) is int and row["changed"] == row["selected"] == 7 and row["docs"] == 0
         and row.get("roster") == [list(pair) for pair in EXTENDED_ROSTER])
    return True


def previous_llvm(cal, report, previous, head, run_id):
    """Same-job exact six actual controls and both attestation receipts."""
    prior = json_role(previous / "private-receipt.json", 32*MIB)
    need(prior["schema"] == "flitz-clang-calibration-private/2"
         and prior["head"] == head and prior["run"] == run_id and prior["attempt"] == 1
         and prior["coverage"] == "UNASSESSED"
         and tuple(prior["llvm_release"]) == cal.LLVM and tuple(prior["gh_release"]) == cal.GH)
    need(len(cal.CASES)==6)
    names = ("gh-version", "attestation-online", "attestation-bundle",
             "clang-c-version", "clang-cxx-version", *(f"case-{i}" for i in range(len(cal.CASES))))
    need(type(prior["commands"]) is list and len(prior["commands"]) == len(names)==11)
    raws = {name: retained_command(cal, previous, name, row)
            for name, row in zip(names, prior["commands"])}
    a, b = prior["commands"][1:3]
    archive = Path(a["argv"][3])
    bundle = Path(b["argv"][-1])
    gh = previous / "gh"
    need(archive.parent == bundle.parent == previous
         and re.fullmatch(r"llvm\.tar(?:\.attempt-[23])?\.zst", archive.name)
         and re.fullmatch(r"llvm-attestation(?:\.attempt-[23])?\.jsonl", bundle.name))
    need(a["argv"] == list(map(str, cal.attestation_args(gh, archive)))
         and b["argv"] == list(map(str, cal.attestation_args(gh, archive, bundle))))
    need(exact(archive, cal.LLVM[1]) == {"bytes": cal.LLVM[1], "sha256": cal.LLVM[2]}
         and exact(bundle, cal.LLVM_BUNDLE[1]) == {"bytes": cal.LLVM_BUNDLE[1], "sha256": cal.LLVM_BUNDLE[2]}
         and exact(gh, 80*MIB) == prior["gh_files"]["gh"])
    cal.verified_subject(raws["attestation-online"])
    cal.verified_subject(raws["attestation-bundle"])
    prefix = prior["extraction"]["package_prefix"]
    need(type(prefix) is str and (prefix == "" or re.fullmatch(r"[a-zA-Z0-9_.+-]+", prefix))
         and prefix not in (".", ".."))
    llvm = root(str(previous / "llvm" / prefix))
    files = cal.inventory(llvm, prior["extraction"])
    need(files == prior["llvm_files"])
    compiler = {"c": str(cal.actor_path(llvm, "clang", files)),
                "cxx": str(cal.actor_path(llvm, "clang++", files))}
    banners = {}
    for lang, name, index in (("c", "clang-c-version", 3), ("cxx", "clang-cxx-version", 4)):
        need(prior["commands"][index]["argv"] == [compiler[lang], "--version"])
        banner = raws[name].decode("utf-8").splitlines()[0]
        need(re.fullmatch(r"clang version 23\.1\.8(?: [\x20-\x7e]+)?", banner))
        banners[lang] = banner
    need(banners["c"] == banners["cxx"] and len(prior["cases"]) == 6)
    for i, (name, body, standard, positive) in enumerate(cal.CASES):
        case = prior["cases"][i]
        source, output = previous / name, previous / ("case-" + str(i) + ".sarif")
        lang = "c" if name.endswith(".c") else "cxx"
        ident, raw = exact(output, cal.FILE_CAP, True)
        expected = [compiler[lang], "-std=" + standard, "-Wall", "-Wextra", "-Wpedantic", "-O0", "-nostdinc"]
        if lang == "cxx":
            expected.append("-nostdinc++")
        expected += ["-fno-caret-diagnostics", "--analyze", "-Xanalyzer", "-analyzer-output=sarif", str(source), "-o", str(output)]
        materials=cal.known_material(previous,name,body)
        identities={p:report.identity(b) for p,b in materials.items()}
        need(prior["commands"][i+5]["argv"] == expected
             and case["role"]["source"] == str(source) and case["role"]["report"] == str(output)
             and case["positive"] is positive and case["report"] == ident
             and case["source"] == report.identity(body) and case["materials"]==identities
             and all(exact(Path(p),len(b),True)==(identities[p],b) for p,b in materials.items())
             and case["counts"] == cal.case_result(raw, report, banners[lang], source, positive, materials))
        _, serr = exact(previous / ("case-" + str(i) + ".stderr"), cal.FILE_CAP, True)
        context=cal.include_context(str(source),materials,set(materials),[])
        textual = cal.textminimal_join(raw,report,banners[lang],raws["case-"+str(i)],serr,{p:p for p in materials},context)
        need(case["textminimal"] == textual and textual["warning_headers"] == int(positive)
             and textual["include_context_frames"]==(2 if name==cal.KNOWN_NESTED_POSITIVE else 0)
             and textual["include_context_chains"]==int(name==cal.KNOWN_NESTED_POSITIVE)
             and not textual["reused_include_context"])
    summary = prior["reports"]["summary"]
    need(summary["selected"] == summary["completed_reports"] == 6
         and summary["reported_findings"] == 3 and summary["failed_or_held"] == 0
         and summary["reports_with_diagnostics"] == 3
         and sum(c["textminimal"]["warning_headers"] for c in prior["cases"]) == 3
         and sum(c["textminimal"]["include_context_frames"] for c in prior["cases"]) == 2)
    return prior, llvm, files, compiler, archive, bundle


def source_bytes(root_path, policy):
    material = {}
    for name, count, sha, git in policy["material"]:
        stored, raw = exact(root_path / name, count, True)
        need(stored == {"bytes": count, "sha256": sha})
        need(hashlib.sha1(b"blob " + str(len(raw)).encode() + b"\0" + raw).hexdigest() == git)
        material[name] = raw
    return material


def system_tool(name):
    # The public hosted image supplies these ordinary OS actors. Exact current
    # bytes and ownership are measured rather than inventing a fixed image hash.
    path = Path("/usr/bin") / name
    resolved = path.resolve(strict=True)
    st = resolved.stat()
    need(resolved.is_relative_to(Path("/usr/bin")) and st.st_uid == 0
         and stat.S_ISREG(st.st_mode) and not st.st_mode & 0o022
         and not os.access(resolved, os.W_OK) and os.access(resolved, os.X_OK))
    return {"path": str(resolved), **exact(resolved, 128*MIB)}


def tracked_source(cal, observer, material_gate, static_raw, git, source, head, work, env,
                   commands, label, deadline):
    return observer.native_observation(cal, material_gate, static_raw, git, source, head,
                                       work, env, commands, label, deadline)

def main():
    need(sys.flags.isolated and sys.flags.no_site and sys.flags.dont_write_bytecode
         and not sys.flags.optimize and sys.version_info[:3] == (3,15,3)
         and sys.platform == "linux" and os.uname().machine == "x86_64")
    need(field("RUNNER_ENVIRONMENT") == "github-hosted" and field("RUNNER_ARCH") == "X64"
         and field("RUNNER_OS") == "Linux" and field("GITHUB_REPOSITORY") == "strmt7/FlitzFS"
         and field("GITHUB_EVENT_NAME") in ("workflow_dispatch", "push") and field("GITHUB_REF") == "refs/heads/main"
         and field("GITHUB_RUN_ATTEMPT") == "1" and field("FLITZ_L0_PUBLIC") == "public:false"
         and field("GITHUB_ACTOR") == field("GITHUB_TRIGGERING_ACTOR") == "strmt7"
         and "GH_TOKEN" not in os.environ and "GITHUB_TOKEN" not in os.environ)
    head, run_id = field("GITHUB_SHA"), field("GITHUB_RUN_ID")
    need(re.fullmatch(r"[0-9a-f]{40}", head) and head == field("EXPECTED_HEAD") == field("GITHUB_WORKFLOW_SHA")
         and field("GITHUB_WORKFLOW_REF") == "strmt7/FlitzFS/.github/workflows/clang-fs-l0-configuration.yml@refs/heads/main"
         and re.fullmatch(r"[0-9]{1,32}", run_id))
    temporary, src = root(field("RUNNER_TEMP")), root(field("GITHUB_WORKSPACE"))
    need(not temporary.is_relative_to(src) and not src.is_relative_to(temporary)
         and shutil.disk_usage(temporary).free >= 5*GIB)
    previous = root(str(temporary / ("flitz-clang-calibration-" + run_id)))
    work = temporary / ("flitz-clang-fs-l0-" + run_id)
    need(not os.path.lexists(work))
    work.mkdir(mode=0o700)
    for name in ("home", "tmp", "source", "reports"):
        (work / name).mkdir(mode=0o700)
    source, reports = work / "source", work / "reports"
    mark("first-party")
    ci = src / "tools/ci"
    cal = module(ci / "clang_known_calibration.py", "flitz_l0_calibration")
    stock = module(ci / "prepare_hosted_tools.py", "flitz_l0_stock")
    report = module(ci / "clang_sarif_observation.py", "flitz_l0_observation")
    guard = module(ci / "clang_compile_admission.py", "flitz_l0_admission")
    joiner = module(ci / "clang_cmake_roster.py", "flitz_l0_join")
    capture = module(ci / "clang_configuration_capture.py", "flitz_l0_capture")
    profile_gate = module(ci / "clang_fs_l0_profile.py", "flitz_l0_profile")
    policy_raw = pin(ci / "clang_fs_l0_policy.json")
    reference = profile_gate.load_policy(policy_raw)
    material_gate = module(ci / "clang_fs_l0_material.py", "flitz_l0_material")
    observer = module(ci / "clang_fs_l0_material_current.py", "flitz_l0_material_current")
    static_raw = pin(ci / "clang_fs_l0_material_enrollment.json")
    push_admission = push_route = push_gate = None
    live_policy_state = None
    if field("GITHUB_EVENT_NAME") == "push":
        push_gate = module(ci / "clang_public_push_gate.py", "exact_configure_push")
        push_route = module(ci / "clang_public_push_route.py", "exact_configure_route")
        route_owner = push_route
        if cal.ordinary_live_policy(os.environ):
            live_policy_state = cal.read_current_route_policy(src)
            route_raw = live_policy_state["body"]
            route_owner = cal.live_policy_route(material_gate, push_route, push_gate, live_policy_state)
        else:
            route_raw = pin(ci / "clang_public_push_route_policy.json")
        push_admission = push_gate.verify_push(os.environ, material_gate=material_gate,
                                               route_gate=route_owner, static_raw=static_raw,
                                               route_raw=route_raw)
        push_basis(push_admission, push_route, push_gate)
    selection = extended_selection(field("FLITZ_L0_PROFILE_SELECTION"), field("GITHUB_JOB"),
                                    field("GITHUB_EVENT_NAME"), push_admission)
    receipts = selection == "extended-receipts"
    extended = selection is True
    need(receipts or extended or selection is False)
    stock.hosted()
    need(stock.ARTIFACTS[("cmake", "linux")] == ("4.5.2", *CMAKE))
    mark("previous-calibration")
    prior, llvm, llvm_files, compiler, llvm_archive, llvm_bundle = previous_llvm(
        cal, report, previous, head, run_id)
    need(push_basis(prior.get("push_admission"), push_route, push_gate) ==
         push_basis(push_admission, push_route, push_gate))
    mark("material")
    initial, initial_receipt = observer.read_initial(material_gate, static_raw, src, temporary, head, run_id)
    env = {"HOME": str(work / "home"), "TMPDIR": str(work / "tmp"),
           "PATH": "/usr/bin:/bin", "LC_ALL": "C", "LANG": "C",
           "RUNNER_TRACKING_ID": field("RUNNER_TRACKING_ID"), "NO_COLOR": "1"}
    deadline = time.monotonic() + 15*60
    commands = []
    mark("tracked-source")
    git = system_tool("git")
    need(git == observer.protected_git())
    tracked = tracked_source(cal, observer, material_gate, static_raw, git, src, head, work, env, commands,
                             "tracked-source", deadline)
    need(observer.same_observation(initial, tracked))
    derive = (profile_gate.derive_receipt_extended_current_policy if receipts else
              profile_gate.derive_extended_current_policy if extended else profile_gate.derive_current_policy)
    policy = derive(policy_raw, static_raw, tracked, material_gate)
    material = tracked["bodies"]
    need(profile_gate.verify_material(material, policy["material"]) == policy["counts"]["materialBytes"])
    for name, body in material.items():
        p = source / name
        p.parent.mkdir(parents=True, exist_ok=True)
        save(p, body)
    need(observer.selected_bodies(material_gate, static_raw, source) == source_bytes(source, policy) == material)
    save(work / "current-manifest.json", tracked["manifest"])
    derived_policy_raw = material_gate.canonical_json(policy)
    save(work / "current-policy.json", derived_policy_raw)
    mark("cmake-download")
    archive, downloaded = cal.fetch(stock, work, "cmake.tar.gz", CMAKE)
    mark("cmake-extract")
    cmake_root, extracted = stock.extract_tar(archive, work / "cmake", "cmake")
    cmake_root = root(str(cmake_root))
    need(cmake_root.is_relative_to(work))
    cmake_files = cal.inventory(cmake_root, extracted)
    cmake = (cmake_root / "bin/cmake").resolve(strict=True)
    need(cmake.is_relative_to(cmake_root) and os.access(cmake, os.X_OK))
    exact_cmake = exact(cmake, 256*MIB)
    need(cmake_files[cmake.relative_to(cmake_root).as_posix()] == exact_cmake)
    mark("system-tools")
    system = {name: system_tool(name) for name in
              ("make", "ld", "ar", "ranlib", "nm", "objdump", "strip", "readelf", "objcopy")}
    py = Path(sys.executable).resolve(strict=True)
    python_id = exact(py, 128*MIB)
    mark("cmake-version")
    cmd, out, err = cal.command([cmake, "--version"], work, env, "cmake-version", deadline)
    commands.append(cmd)
    need(cmd["rc"] == 0 and cmd["reason"] == "natural" and not err
         and out.decode("utf-8").splitlines()[0] == "cmake version 4.5.2")
    cmd, out, err = cal.command([system["make"]["path"], "--version"], work, env, "make-version", deadline)
    commands.append(cmd)
    need(cmd["rc"] == 0 and cmd["reason"] == "natural" and not err
         and re.fullmatch(r"GNU Make [0-9]+\.[0-9]+(?:\.[0-9]+)?", out.decode("utf-8").splitlines()[0]))
    mark("configure")
    build = source / "build-portable"
    query = build / ".cmake/api/v1/query"
    query.mkdir(parents=True, mode=0o700)
    save(query / "codemodel-v2", b"")
    save(query / "toolchains-v1", b"")
    argv = [cmake, "-S", source, "-B", build, "-G", "Unix Makefiles",
            "-DCMAKE_BUILD_TYPE:STRING=Release", "-DCMAKE_EXPORT_COMPILE_COMMANDS:BOOL=ON",
            "-DCMAKE_C_COMPILER:FILEPATH=" + compiler["c"], "-DCMAKE_CXX_COMPILER:FILEPATH=" + compiler["cxx"],
            "-DPython3_EXECUTABLE:FILEPATH=" + str(py),
            "-DCMAKE_FIND_USE_PACKAGE_REGISTRY:BOOL=OFF", "-DCMAKE_FIND_USE_SYSTEM_PACKAGE_REGISTRY:BOOL=OFF",
            "-DFLITZFS_EXTENT_REFERENCE_SOURCE:PATH=", "-DFLITZFS_INSTALLED_AMD_PACKAGE_DIR:PATH=",
            "-DFLITZFS_INSTALLED_AMD_MANIFEST_SHA256:STRING=", "-DFLITZFS_WINFSP_SDK:PATH=",
            "-DFLITZFS_RAM_SOURCE_COMMIT:STRING=", "-DFLITZFS_DOKAN_SDK:PATH="]
    for key, name in (("MAKE_PROGRAM","make"), ("LINKER","ld"), ("AR","ar"), ("RANLIB","ranlib"),
                      ("NM","nm"), ("OBJDUMP","objdump"), ("STRIP","strip"), ("READELF","readelf"),
                      ("OBJCOPY","objcopy")):
        argv.append("-DCMAKE_" + key + ":FILEPATH=" + system[name]["path"])
    argv.extend("-D" + key + ":BOOL=" + value for key, value in policy["options"].items())
    cmd, _, err = cal.command(argv, work, env, "configure", deadline)
    commands.append(cmd)
    need(cmd["rc"] == 0 and cmd["reason"] == "natural" and cmd["retired"] is True)
    # CMake may execute genuine compiler/toolchain probes during configure;
    # no --build, CTest, product TU execution or analyzer action is admitted.
    # Preserve diagnostic streams and their nonempty status.
    mark("capture")
    profile = {"source_root": str(source), "build_root": str(build), "report_root": str(reports),
               "compiler": compiler, "include_roots": [str(source / p) for p in policy["includes"]],
               "generator": "Unix Makefiles", "configuration": "Release"}
    result = capture.capture(profile, {"path": str(cmake), **exact_cmake}, guard, joiner)
    mark("profile")
    _, cache = exact(build / "CMakeCache.txt", MIB, True)
    stage_material = observer.selected_bodies(material_gate, static_raw, source)
    need(stage_material == material)
    verify = (profile_gate.verify_receipt_extended_current_configured if receipts else
              profile_gate.verify_extended_current_configured if extended else profile_gate.verify_current_configured)
    final = verify(result, policy_raw, static_raw, {**tracked, "bodies": stage_material}, material_gate, cache)
    expected_state = ("FS_RECEIPT_EXTENDED_SELECTED_CONFIGURATION_COMPOSITION_ONLY" if receipts else
                      "FS_EXTENDED_SELECTED_CONFIGURATION_COMPOSITION_ONLY" if extended else
                      "FS_L0_SELECTED_CONFIGURATION_COMPOSITION_ONLY")
    need(final["state"] == expected_state)
    mark("final-custody")
    need(source_bytes(src, policy) == source_bytes(source, policy) == material
         and observer.selected_bodies(material_gate, static_raw, src)
             == observer.selected_bodies(material_gate, static_raw, source) == material
         and exact(work / "current-manifest.json", 2*MIB) == observer.identity(tracked["manifest"])
         and exact(work / "current-policy.json", MIB) == observer.identity(derived_policy_raw)
         and cal.inventory(llvm, prior["extraction"]) == llvm_files
         and cal.inventory(cmake_root, extracted) == cmake_files
         and exact(llvm_archive, cal.LLVM[1])["sha256"] == cal.LLVM[2]
         and exact(llvm_bundle, cal.LLVM_BUNDLE[1])["sha256"] == cal.LLVM_BUNDLE[2]
         and exact(archive, CMAKE[1]) == {"bytes": CMAKE[1], "sha256": CMAKE[2]}
         and all(system_tool(name) == pin for name, pin in system.items())
         and exact(py, 128*MIB) == python_id and not any(reports.iterdir()))
    for name in PINS:
        if live_policy_state is not None and name == "clang_public_push_route_policy.json":
            cal.rejoin_current_route_policy(src, live_policy_state)
        else:
            pin(ci / name)
    mark("final-tracked-source")
    final_tracked = tracked_source(cal, observer, material_gate, static_raw, git, src, head, work, env,
                                   commands, "final-tracked-source", deadline)
    initial_final, final_initial_receipt = observer.read_initial(
        material_gate, static_raw, src, temporary, head, run_id)
    need(observer.same_observation(final_tracked, tracked)
         and observer.same_observation(initial_final, tracked)
         and final_initial_receipt == initial_receipt and system_tool("git") == git)
    # Each config reply was re-read by capture. Preserve complete private
    # material/provision/profile/receipts, no public logs of source or paths.
    mark("receipt")
    schema = ("flitz-clang-fs-l0-receipt-extended-configuration-private/1" if receipts else
              "flitz-clang-fs-l0-extended-configuration-private/1" if extended else
              "flitz-clang-fs-l0-configuration-private/2")
    cal.save_json(work / "private-receipt.json",
                  {"schema": schema, "head": head, "run": run_id,
                   "source_policy_commit": policy["sourceCommit"], "source_policy_tree": policy["sourceTree"],
                   "historical_policy_commit": reference["sourceCommit"], "historical_policy_tree": reference["sourceTree"],
                   "initial_material_receipt": initial_receipt,
                   "material_manifest": observer.identity(tracked["manifest"]),
                   "current_policy": observer.identity(derived_policy_raw),
                   "known_controls_receipt": exact(previous / "private-receipt.json", 32*MIB),
                   "cmake_release": CMAKE, "download": downloaded, "extraction": extracted,
                   "cmake_inventory": cmake_files, "cmake_actor": {"path": str(cmake), **exact_cmake},
                   "compiler": compiler, "system": system, "python": {"path": str(py), **python_id},
                   "commands": commands, "configuration_capture": result, "composition": final,
                   "tracked_git": git, "tracked_source": observer.observation_identity(tracked),
                   "tracked_source_final": observer.observation_identity(final_tracked),
                   "coverage": "UNASSESSED", "push_admission": push_admission})
    counts = policy["counts"]
    if receipts:
        need((counts["material"], counts["sourceRoles"], counts["potentialTU"], counts["headers"],
              counts["cmakeRoles"], final["selected_rows"], final["selected_targets"], final["selected_distinct_tu"],
              final["not_configured_tu"]) in ((520, 490, 255, 235, 18, 172, 113, 164, 91),
                                             (522, 492, 256, 236, 18, 172, 113, 164, 92),
                                             (527, 496, 257, 239, 19, 172, 113, 164, 93),
                                             (530, 499, 259, 240, 19, 172, 113, 164, 95),
                                             (535, 503, 261, 242, 20, 172, 113, 164, 97),
                                             (539, 507, 263, 244, 20, 172, 113, 164, 99)))
        print(f"CLANG_FS_L0_RECEIPTS_EXTENDED_CONFIG_V1 state=OBSERVED source_roles={counts['material']} "
              f"configured_rows=172 configured_targets=113 distinct_tu=164 not_configured_tu={final['not_configured_tu']} "
              f"headers_unassessed={counts['headers']} "
              f"tracked_source_roles={counts['sourceRoles']} tracked_cmake_roles={counts['cmakeRoles']} "
              "manifest_sha256="+observer.identity(tracked["manifest"])["sha256"]+" "
              f"configure_diagnostics={int(bool(err))} product_build=NO analyzer=NO repository_coverage=UNASSESSED")
    elif extended:
        need((counts["material"], counts["sourceRoles"], counts["potentialTU"], counts["headers"],
              counts["cmakeRoles"], final["selected_rows"], final["selected_targets"], final["selected_distinct_tu"],
              final["not_configured_tu"]) in ((513, 484, 253, 231, 17, 170, 111, 162, 91),
                                             (520, 490, 255, 235, 18, 170, 111, 162, 93),
                                             (522, 492, 256, 236, 18, 170, 111, 162, 94),
                                             (527, 496, 257, 239, 19, 170, 111, 162, 95),
                                             (530, 499, 259, 240, 19, 170, 111, 162, 97),
                                             (535, 503, 261, 242, 20, 170, 111, 162, 99),
                                             (539, 507, 263, 244, 20, 170, 111, 162, 101)))
        print(f"CLANG_FS_L0_EXTENDED_CONFIG_V1 state=OBSERVED source_roles={counts['material']} "
              f"configured_rows=170 configured_targets=111 distinct_tu=162 not_configured_tu={final['not_configured_tu']} "
              f"headers_unassessed={counts['headers']} "
              f"tracked_source_roles={counts['sourceRoles']} tracked_cmake_roles={counts['cmakeRoles']} "
              "manifest_sha256="+observer.identity(tracked["manifest"])["sha256"]+" "
              f"configure_diagnostics={int(bool(err))} product_build=NO analyzer=NO repository_coverage=UNASSESSED")
    else:
        print(f"CLANG_FS_L0_CONFIG_V2 state=OBSERVED source_roles={counts['material']} configured_rows=166 "
              f"configured_targets=107 distinct_tu=158 not_configured_tu={final['not_configured_tu']} "
              f"headers_unassessed={counts['headers']} "
              f"tracked_source_roles={counts['sourceRoles']} tracked_cmake_roles={counts['cmakeRoles']} "
              "manifest_sha256="+observer.identity(tracked["manifest"])["sha256"]+" "
              f"configure_diagnostics={int(bool(err))} product_build=NO analyzer=NO repository_coverage=UNASSESSED")


if __name__ == "__main__":
    try:
        main()
    except Exception:
        print("CLANG_FS_L0_CONFIG_V2 state=HOLD phase=" + phase
              + " repository_coverage=UNASSESSED", flush=True)
        raise SystemExit(78) from None
