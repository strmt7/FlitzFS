"""First-party, manual public-hosted FlitzFS L0 configuration custody only.

The same job must first qualify the exact LLVM release on four known cases.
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
    "clang_known_calibration.py": (27834, "5234efe5ee5e9e8676779a0ac5ea29e103c8917477729516f852d4f7d458b7a5"),
    "prepare_hosted_tools.py": (23773, "d2eb427d71c56a30e1d477da2aa3d2796be799a6716167467150554d0833cf15"),
    "clang_sarif_observation.py": (9569, "b1be943f135e60fee3916b4050ed476176148a6221a0500ea8c46f5b8b043c09"),
    "clang_compile_admission.py": (11788, "dccbdfd5c37eb2b3ca9ae062a798a017219dbe01067303c1e2656a297a17e2cb"),
    "clang_cmake_roster.py": (8231, "420b88fa5e46dfa2a105b1864d41da58703c3deac72aeee6e8cdc2992ef4744f"),
    "clang_configuration_capture.py": (7316, "07afb6160acc3ab9a4659714babbd05051983cfa0c3367a062db915b295e0601"),
    "clang_fs_l0_profile.py": (13412, "3ae447b6406b2e56074f1e8842e46c44aa75254f900da67528ca4b122312d281"),
    "clang_fs_l0_policy.json": (162939, "cf292211a94bfa1296ac3c8d9b2a8392a2c1bef2ea65d6de40f33a51c2f6608d"),
}
CMAKE = (
    "https://github.com/Kitware/CMake/releases/download/v4.5.2/cmake-4.5.2-linux-x86_64.tar.gz",
    66999551, "0a00a79ae6bf9f829d9b88a9b1a770db7a5d6fc188cc18cdec698916ec9c257a",
)
PHASES = ("host", "first-party", "previous-calibration", "llvm-custody",
          "material", "cmake-download", "cmake-extract", "system-tools",
          "cmake-version", "configure", "capture", "profile", "final-custody", "receipt")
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


def previous_llvm(cal, report, previous, head, run_id):
    """Same-job exact four actual controls and both attestation receipts."""
    prior = json_role(previous / "private-receipt.json", 32*MIB)
    need(prior["schema"] == "flitz-clang-calibration-private/1"
         and prior["head"] == head and prior["run"] == run_id and prior["attempt"] == 1
         and prior["coverage"] == "UNASSESSED"
         and tuple(prior["llvm_release"]) == cal.LLVM and tuple(prior["gh_release"]) == cal.GH)
    names = ("gh-version", "attestation-online", "attestation-bundle",
             "clang-c-version", "clang-cxx-version", "case-0", "case-1", "case-2", "case-3")
    need(type(prior["commands"]) is list and len(prior["commands"]) == len(names))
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
    need(banners["c"] == banners["cxx"] and len(prior["cases"]) == 4)
    for i, (name, body, standard, positive) in enumerate(cal.CASES):
        case = prior["cases"][i]
        source, output = previous / name, previous / ("case-" + str(i) + ".sarif")
        lang = "c" if name.endswith(".c") else "cxx"
        ident, raw = exact(output, cal.FILE_CAP, True)
        expected = [compiler[lang], "-std=" + standard, "-Wall", "-Wextra", "-Wpedantic", "-O0", "-nostdinc"]
        if lang == "cxx":
            expected.append("-nostdinc++")
        expected += ["--analyze", "-Xanalyzer", "-analyzer-output=sarif", str(source), "-o", str(output)]
        need(prior["commands"][i+5]["argv"] == expected
             and case["role"]["source"] == str(source) and case["role"]["report"] == str(output)
             and case["positive"] is positive and case["report"] == ident
             and case["source"] == report.identity(body) and exact(source, len(body), True)[1] == body
             and case["counts"] == cal.case_result(raw, report, banners[lang], source, positive))
    summary = prior["reports"]["summary"]
    need(summary["selected"] == summary["completed_reports"] == 4
         and summary["reported_findings"] == 2 and summary["failed_or_held"] == 0)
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


def main():
    need(sys.flags.isolated and sys.flags.no_site and sys.flags.dont_write_bytecode
         and not sys.flags.optimize and sys.version_info[:3] == (3,15,3)
         and sys.platform == "linux" and os.uname().machine == "x86_64")
    need(field("RUNNER_ENVIRONMENT") == "github-hosted" and field("RUNNER_ARCH") == "X64"
         and field("RUNNER_OS") == "Linux" and field("GITHUB_REPOSITORY") == "strmt7/FlitzFS"
         and field("GITHUB_EVENT_NAME") == "workflow_dispatch" and field("GITHUB_REF") == "refs/heads/main"
         and field("GITHUB_RUN_ATTEMPT") == "1" and field("FLITZ_L0_PUBLIC") == "public:false"
         and "GH_TOKEN" not in os.environ and "GITHUB_TOKEN" not in os.environ)
    head, run_id = field("GITHUB_SHA"), field("GITHUB_RUN_ID")
    need(re.fullmatch(r"[0-9a-f]{40}", head) and head == field("EXPECTED_HEAD")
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
    policy = profile_gate.load_policy(policy_raw)
    stock.hosted()
    need(stock.ARTIFACTS[("cmake", "linux")] == ("4.5.2", *CMAKE))
    mark("previous-calibration")
    prior, llvm, llvm_files, compiler, llvm_archive, llvm_bundle = previous_llvm(
        cal, report, previous, head, run_id)
    mark("material")
    material = source_bytes(src, policy)
    need(profile_gate.verify_material(material, policy["material"]) == 9545513)
    for name, body in material.items():
        p = source / name
        p.parent.mkdir(parents=True, exist_ok=True)
        save(p, body)
    need(source_bytes(source, policy) == material)
    env = {"HOME": str(work / "home"), "TMPDIR": str(work / "tmp"),
           "PATH": "/usr/bin:/bin", "LC_ALL": "C", "LANG": "C",
           "RUNNER_TRACKING_ID": field("RUNNER_TRACKING_ID"), "NO_COLOR": "1"}
    deadline = time.monotonic() + 15*60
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
    commands = []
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
            "-DFLITZFS_RAM_SOURCE_COMMIT:STRING="]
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
    final = profile_gate.verify_configured(result, policy_raw, cache, source_bytes(source, policy))
    need(final["state"] == "FS_L0_SELECTED_CONFIGURATION_COMPOSITION_ONLY")
    mark("final-custody")
    need(source_bytes(src, policy) == source_bytes(source, policy) == material
         and cal.inventory(llvm, prior["extraction"]) == llvm_files
         and cal.inventory(cmake_root, extracted) == cmake_files
         and exact(llvm_archive, cal.LLVM[1])["sha256"] == cal.LLVM[2]
         and exact(llvm_bundle, cal.LLVM_BUNDLE[1])["sha256"] == cal.LLVM_BUNDLE[2]
         and exact(archive, CMAKE[1]) == {"bytes": CMAKE[1], "sha256": CMAKE[2]}
         and all(system_tool(name) == pin for name, pin in system.items())
         and exact(py, 128*MIB) == python_id and not any(reports.iterdir()))
    for name in PINS:
        pin(ci / name)
    # Each config reply was re-read by capture. Preserve complete private
    # material/provision/profile/receipts, no public logs of source or paths.
    mark("receipt")
    cal.save_json(work / "private-receipt.json",
                  {"schema": "flitz-clang-fs-l0-configuration-private/1", "head": head, "run": run_id,
                   "source_policy_commit": policy["sourceCommit"], "source_policy_tree": policy["sourceTree"],
                   "known_controls_receipt": exact(previous / "private-receipt.json", 32*MIB),
                   "cmake_release": CMAKE, "download": downloaded, "extraction": extracted,
                   "cmake_inventory": cmake_files, "cmake_actor": {"path": str(cmake), **exact_cmake},
                   "compiler": compiler, "system": system, "python": {"path": str(py), **python_id},
                   "commands": commands, "configuration_capture": result, "composition": final,
                   "coverage": "UNASSESSED"})
    print("CLANG_FS_L0_CONFIG_R2 state=OBSERVED source_roles=458 configured_rows=163 "
          "configured_targets=105 distinct_tu=155 not_configured_tu=85 headers_unassessed=199 "
          f"configure_diagnostics={int(bool(err))} product_build=NO analyzer=NO repository_coverage=UNASSESSED")


if __name__ == "__main__":
    try:
        main()
    except Exception:
        print("CLANG_FS_L0_CONFIG_R2 state=HOLD phase=" + phase
              + " repository_coverage=UNASSESSED", flush=True)
        raise SystemExit(78) from None
