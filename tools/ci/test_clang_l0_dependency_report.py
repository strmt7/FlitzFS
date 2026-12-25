"""Directed fabricated dependency receipts and Clang producer-shaped reports.

No compiler, source scan, external process or provider filesystem activity.
Only exact pre-staged pure module source is loaded by the separate actor.
"""
import copy
import hashlib
import json
import sys
import types
from pathlib import Path

GUARD_PIN = "9f24b16653b256d1b4f3b42c7bb5bdddd8dc40d433226f44a798b0c8789e6063"
BASE_PIN = "b1be943f135e60fee3916b4050ed476176148a6221a0500ea8c46f5b8b043c09"
BANNER = "clang version 23.1.8 (synthetic tested shape)"
TARGET = "flitz_clang_unit_0000"
SOURCE = "/work/source/src/main.cpp"
HEADER = "/work/source/inc/x.h"
LLVM = "/work/llvm/lib/clang/23/include/stddef.h"
SYSTEM = "/usr/include/stdint.h"
CWD = "/work/build"
ROOTS = {"project": "/work/source", "llvm": "/work/llvm"}
BODIES = {
    SOURCE: b"int main() {\n  return 0;\n}\n",
    HEADER: b"\xc3\xa9\tX\r\nxyz\r",
    LLVM: b"// LLVM synthetic\n",
    SYSTEM: b"// system synthetic\n",
}
TOKENS = [SOURCE, "../source/inc/x.h", SYSTEM, LLVM, HEADER, "../source/inc/x.h"]
RAW = (TARGET + ": " + " ".join(TOKENS[:3]) + " \\\n  " + " ".join(TOKENS[3:]) + "\n").encode()


def need(ok):
    if not ok:
        raise AssertionError("synthetic contract")


def load(path, extent, digest):
    p = Path(path)
    need(p.is_file() and not p.is_symlink() and p.stat().st_size == extent)
    with p.open("rb") as f:
        raw = f.read(extent + 1)
    need(len(raw) == extent and hashlib.sha256(raw).hexdigest() == digest)
    module = types.ModuleType("exact_pure_guard")
    exec(compile(raw, str(p), "exec", dont_inherit=True, optimize=0), module.__dict__)
    return module


def changed(value, field, replacement):
    result = copy.deepcopy(value)
    node = result
    for part in field[:-1]:
        node = node[part]
    node[field[-1]] = replacement
    return result


def refusal(call):
    try:
        call()
    except ValueError:
        return 1
    raise AssertionError("directed refusal was accepted")


def report_doc(base, n):
    def artifact(p, i):
        return {"location": {"uri": "file://" + p, "index": i}, "length": len(BODIES[p]),
                "roles": ["resultFile"], "mimeType": "text/plain"}
    paths = sorted(BODIES)
    indices = {p: i for i, p in enumerate(paths)}

    def loc(p, line=1, start=1, end=1):
        return {"physicalLocation": {"artifactLocation": {"uri": "file://" + p, "index": indices[p]},
                "region": {"startLine": line, "startColumn": start, "endColumn": end}}}

    rule = {"id": "core.NullDereference", "name": "core.NullDereference",
            "defaultConfiguration": {"enabled": True, "rank": -1, "level": "warning"},
            "fullDescription": {"text": "PRIVATE-SYNTHETIC"}}
    results = [{"ruleIndex": 0, "ruleId": rule["id"], "level": "warning",
                "message": {"text": "PRIVATE-SYNTHETIC"}, "locations": [loc(p)],
                "partialFingerprints": {"clang/issueHash/v1": "opaque"}} for p in paths]
    # Genuine source shape for a non-point range crossing the Unicode/CRLF
    # header lines; the last point is on the terminal empty physical line.
    ranged = loc(HEADER, 1, 2, 4)
    ranged["physicalLocation"]["region"]["endLine"] = 2
    results[-1]["relatedLocations"] = [loc(HEADER, 3)]
    results[-1]["codeFlows"] = [{"threadFlows": [{"locations": [
        {"location": ranged, "importance": "important"},
        {"location": loc(SOURCE, 2, 3, 3), "importance": "essential"}]}]}]
    return {"$schema": base.SCHEMA, "version": "2.1.0", "runs": [
        {"tool": {"driver": {"name": "clang", "fullName": "clang static analyzer",
          "language": "en-US", "version": BANNER,
          "informationUri": "https://clang.llvm.org/docs/UsersManual.html",
          "rules": [rule] if n else []}}, "results": results if n else [],
         "artifacts": [artifact(p, indices[p]) for p in paths] if n else [],
         "columnKind": "unicodeCodePoints"}]}


def encoded(doc):
    return json.dumps(doc, separators=(",", ":"), ensure_ascii=False).encode("utf-8")


def main():
    need(len(sys.argv) == 3)
    g = load(sys.argv[1], 15434, GUARD_PIN)
    base = load(sys.argv[2], 9569, BASE_PIN)
    roles = {p: {"kind": "project" if p in (SOURCE, HEADER) else ("llvm" if p == LLVM else "system"),
                 "identity": g.identity(body)} for p, body in BODIES.items()}
    project = {p[len(ROOTS["project"]) + 1:]: roles[p]["identity"].copy() for p in (SOURCE, HEADER)}
    llvm = {LLVM[len(ROOTS["llvm"]) + 1:]: roles[LLVM]["identity"].copy()}
    occurrences = [{"token": t, "requested": t if t.startswith("/") else CWD + "/" + t,
                    "resolved": HEADER if t == "../source/inc/x.h" else t} for t in TOKENS]

    def deps(raw=RAW, target=TARGET, source=SOURCE, cwd=CWD, roots=ROOTS,
             occ=occurrences, actual=roles, pp=project, lp=llvm):
        return g.dependency_join(raw, target, source, cwd, roots, occ, actual, pp, lp)

    joined = deps()
    need(g.parse_dependencies(RAW, TARGET) == TOKENS
         and g.parse_dependencies((TARGET + ":\t" + "\t".join(TOKENS) + "\n").encode(), TARGET) == TOKENS)
    need(joined["occurrences"] == 6 and joined["unique_requested"] == 5
         and joined["unique_physical"] == 4 and joined["repository_coverage"] == "UNASSESSED")
    need({x["kind"] for x in joined["roles"].values()} == set(g.KINDS))
    need(g.line_lengths(BODIES[HEADER]) == [3, 3, 0])

    lexical = [
        b"", RAW[:-1], RAW.replace(b"\\\n", b"\\\r\n"), RAW + b"\\\n",
        RAW.replace(TARGET.encode(), b"foreign"), RAW.replace(b": ", b":"),
        RAW.replace(b": ", b":: "), RAW + b"other: x\n", RAW.replace(b"inc/x.h", b"inc/x\\ h"),
        RAW.replace(b"inc/x.h", b"inc/x$h"), RAW.replace(b"inc/x.h", b"inc/x#h"),
        RAW.replace(b"inc/x.h", b"inc//x.h"), RAW.replace(b"inc/x.h", b"inc/\xff"),
        RAW.replace(b"inc/x.h", b"inc/" + b"a" * 256), (TARGET + ":\n").encode(),
    ]
    lexical.append((TARGET + ": " + " ".join(["a"] * (g.MAX_DEPENDENCIES + 1)) + "\n").encode())
    refused_lex = sum(refusal(lambda raw=raw: g.parse_dependencies(raw, TARGET)) for raw in lexical)
    refused_lex += refusal(lambda: g.parse_dependencies(RAW, "foreign"))

    physical = [
        {"occ": occurrences[:-1]}, {"occ": list(reversed(occurrences))},
        {"occ": changed(occurrences, (1, "requested"), HEADER)},
        {"occ": changed(occurrences, (1, "resolved"), SOURCE)},
        {"occ": changed(occurrences, (0, "resolved"), "/unknown")},
        {"actual": {k: v for k, v in roles.items() if k != HEADER}},
        {"actual": {**roles, "/work/source/src/other.cpp": roles[SOURCE]}},
        {"actual": changed(roles, (HEADER, "identity", "bytes"), 0)},
        {"actual": changed(roles, (LLVM, "kind"), "system")},
        {"actual": changed(roles, (SYSTEM, "kind"), "project")},
        {"roots": {"project": "/work/source", "llvm": "/work/source/tool"}},
        {"roots": {"project": "/work/source", "llvm": "/usr/include/tool"}},
        {"cwd": "/work/./build"}, {"source": HEADER + ".absent"},
        {"pp": {"src/main.cpp": project["src/main.cpp"]}},
        {"lp": changed(llvm, ("lib/clang/23/include/stddef.h", "sha256"), "0" * 64)},
    ]
    foreign_occ = copy.deepcopy(occurrences)
    foreign_occ[2]["resolved"] = "/outside/stdint.h"
    foreign_roles = {k: v for k, v in roles.items() if k != SYSTEM}
    foreign_roles["/outside/stdint.h"] = roles[SYSTEM]
    physical.append({"occ": foreign_occ, "actual": foreign_roles})
    refused_physical = sum(refusal(lambda change=change: deps(**change)) for change in physical)

    doc = report_doc(base, 4)
    report = encoded(doc)

    def reports(d=doc, bodies=BODIES, receipt=joined):
        return g.report_join(encoded(d), BANNER, receipt, bodies, base.report)

    observed = reports()
    need(observed["state"] == "OBSERVED_PRODUCER_LOCATION_JOIN"
         and observed["primary_counts"] == {k: 1 for k in g.KINDS}
         and observed["producer_observed_findings"] == 4 and observed["physical_locations"] == 7
         and observed["index_order_conflicts"] == 0 and observed["artifacts"] == 4
         and observed["raw"] == g.identity(report))
    zero = reports(report_doc(base, 0), {})
    need(zero["producer_observed_findings"] == 0 and zero["artifacts"] == 0
         and zero["state"] == "OBSERVED_PRODUCER_LOCATION_JOIN"
         and zero["repository_coverage"] == "UNASSESSED")

    # Exact upstream insertion-order explicit index + sorted URI array
    # discrepancy. Both location indices change consistently; no false clean
    # and no rewritten report. Two array positions disagree.
    mismatch = copy.deepcopy(doc)
    def swap_indices(node):
        if type(node) is dict:
            if "uri" in node and "index" in node and node["index"] in (0, 3):
                node["index"] = 3 - node["index"]
            for val in node.values():
                swap_indices(val)
        elif type(node) is list:
            for val in node:
                swap_indices(val)
    swap_indices(mismatch)
    hold = reports(mismatch)
    need(hold["state"] == "HOLD_INDEX_ORDER_DISAGREEMENT"
         and hold["index_order_conflicts"] == 2 and hold["producer_observed_findings"] == 4
         and hold["primary_counts"] == observed["primary_counts"]
         and hold["raw"] == g.identity(encoded(mismatch)))
    need("PRIVATE-SYNTHETIC" not in json.dumps([observed, zero, hold]))

    a = ("runs", 0, "artifacts", 0)
    b = ("runs", 0, "results", 0)
    al = b + ("locations", 0, "physicalLocation", "artifactLocation")
    reg = b + ("locations", 0, "physicalLocation", "region")
    thread = ("runs", 0, "results", 3, "codeFlows", 0, "threadFlows", 0, "locations", 0)
    thread_reg = thread + ("location", "physicalLocation", "region")
    thread_al = thread + ("location", "physicalLocation", "artifactLocation")
    changes = [
        (a + ("location", "uri"), "file://evil/usr/include/stdint.h"),
        (a + ("location", "uri"), "file:///usr/include/../include/stdint.h"),
        (a + ("location", "uri"), "file:///usr/include/%73tdint.h"),
        (a + ("location", "uri"), "file:///usr/include/stdint.h?x"),
        (a + ("location", "uri"), "file:///usr/include/stdint.h#x"),
        (a + ("location", "uri"), "file:///usr/include/%2Fstdint.h"),
        (a + ("location", "index"), True), (a + ("location", "index"), 1),
        (a + ("length",), len(BODIES[SYSTEM]) + 1), (a + ("roles",), ["other"]),
        (a + ("mimeType",), "application/octet-stream"),
        (a + ("location", "uri"), "file:///outside/unknown.h"),
        (al + ("index",), 1), (al + ("uri",), "file://" + SOURCE),
        (reg + ("startLine",), True), (reg + ("startLine",), 99),
        (reg + ("startColumn",), 0), (reg + ("endColumn",), 2),
        (b + ("ruleIndex",), 1), (b + ("locations",), []),
        (b + ("locations",), [{"physicalLocation": {}}]), (b + ("level",), "error"),
        (thread + ("importance",), "foreign"),
        (thread_reg + ("startColumn",), 5), (thread_reg + ("endLine",), 4),
        (thread_al + ("uri",), "file:///outside/unknown.h"),
        (("runs", 0, "results", 3, "relatedLocations"), [{"physicalLocation": {}}]),
        (("runs", 0, "results", 3, "codeFlows"), []),
        (("runs", 0, "artifacts"), list(reversed(doc["runs"][0]["artifacts"]))),
    ]
    refused_report = sum(refusal(lambda key=key, val=val: reports(changed(doc, key, val)))
                         for key, val in changes)
    modified = copy.deepcopy(doc)
    modified["runs"][0]["results"][0]["hostedViewerUri"] = "file:///foreign"
    refused_report += refusal(lambda: reports(modified))
    refused_report += refusal(lambda: reports(doc, {k: v for k, v in BODIES.items() if k != HEADER}))
    refused_report += refusal(lambda: reports(doc, {**BODIES, HEADER: b"bad"}))
    refused_report += refusal(lambda: reports(doc, {**BODIES, "/foreign.h": b"bad"}))
    refused_report += refusal(lambda: reports(doc, BODIES, {**joined, "state": "unknown"}))
    bad_bodies = {**BODIES, HEADER: b"\xff" * len(BODIES[HEADER])}
    bad_receipt = changed(joined, ("roles", HEADER, "identity"), g.identity(bad_bodies[HEADER]))
    refused_report += refusal(lambda: reports(doc, bad_bodies, bad_receipt))
    refused_report += refusal(lambda: g.report_join(report[:-1], BANNER, joined, BODIES, base.report))
    need((refused_lex, refused_physical, refused_report) == (17, 17, 36))
    print("CLANG_DEPENDENCY_REPORT_JOIN_R1 fabricated_dependencies=6 physical_roles=4 "
          "reports=3 findings=4 index_order_hold=1 refused=70 compiler=NO analysis=NO coverage=UNASSESSED")


if __name__ == "__main__":
    main()
