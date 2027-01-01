"""Pure exact native route controls. No process, filesystem or Git command."""
import copy
import hashlib
import json
import unittest

G = None
M = None
R = None
STATIC = None
POLICY = None
SUMMARY_POLICY = None
HISTORICAL = None
HISTORICAL_BODIES = None
HISTORICAL_LICENSE = None


def encode(doc):
    return json.dumps(doc, separators=(",", ":"), ensure_ascii=True).encode("ascii")


def historical_need(ok):
    if not ok:
        raise ValueError("HISTORICAL_REFERENCE_HOLD")


def historical_reference(raw, policy):
    historical_need(type(raw) is bytes and 0 < len(raw) <= 65536)
    try:
        doc = json.loads(raw.decode("ascii"))
    except (ValueError, RecursionError):
        raise ValueError("HISTORICAL_REFERENCE_HOLD") from None
    historical_need(type(doc) is dict and encode(doc)==raw and set(doc)==
                    {"schema","anchor","license","relations","roles","authority"})
    historical_need(doc["schema"]=="flitz-fs-historical-source-reference/1")
    anchor=doc["anchor"]
    historical_need(type(anchor) is dict and set(anchor)==
                    {"head","tree","leaves","workflows","controls","controlBytes",
                     "lexicalReferralPairs","reusableWorkflowJobs","scope"})
    historical_need(anchor["head"]=="f8daaf2fd34400bb0d4779ee3c262c7b5c2d1ac3" and anchor["tree"]=="021f6ae8861847e3a9deab4e7174a8d2eb560b29" and
                    anchor["leaves"]==2064 and anchor["workflows"]==55 and anchor["controls"]==352 and
                    anchor["controlBytes"]==6810175 and anchor["lexicalReferralPairs"]==202 and
                    anchor["reusableWorkflowJobs"]==0 and anchor["scope"]=="STATIC_SOURCE_RELATION_ONLY")
    historical_need(doc["authority"]=={"historicalReferenceOnly":True,"currentExecution":False,
                    "automaticRearm":False,"newSkip":False,"scanner":False,"rights":"UNASSESSED"})
    historical_need(all(type(doc["authority"][k]) is bool for k in doc["authority"] if k!="rights"))
    def hex_id(v,width):
        return type(v) is str and len(v)==width and all(c in "0123456789abcdef" for c in v)
    def pins(v,keys):
        historical_need(type(v) is dict and set(v)==keys and type(v["bytes"]) is int and
                        0<v["bytes"]<=1024*1024 and hex_id(v["sha256"],64) and
                        hex_id(v["nativeSha256"],64))
    historical_need(type(doc["license"]) is dict and set(doc["license"])=={"lf","crlf"})
    for v in doc["license"].values():
        pins(v,{"bytes","sha256","git","nativeSha256"})
        historical_need(hex_id(v["git"],40))
    historical_need(type(doc["roles"]) is list and len(doc["roles"])==25)
    paths=[]
    selected = {p:(mode,role) for p,mode,role in policy["rows"]}
    for v in doc["roles"]:
        pins(v,{"path","mode","bytes","sha256","nativeSha1","nativeSha256"})
        p=v["path"]
        historical_need(type(p) is str and R.path_ok(p) and v["mode"]=="100644" and
                        hex_id(v["nativeSha1"],40) and selected.get(p)==("100644","OTHER_SELECTED"))
        paths.append(p)
    historical_need(paths==sorted(set(paths)))
    historical_need(type(doc["relations"]) is list and len(doc["relations"])==15)
    workflows=[];helpers=[]
    for v in doc["relations"]:
        historical_need(type(v) is dict and set(v)=={"workflow","helper","event","branch","soleChangedPath"})
        w,h=v["workflow"],v["helper"]
        historical_need(type(w) is str and w.startswith(".github/workflows/p0-") and w.endswith(".yml") and
                        type(h) is str and h.startswith("tools/ci/") and
                        (h.endswith(".py") or h.endswith(".ps1")) and
                        v["event"]=="push" and v["branch"]=="main" and v["soleChangedPath"]==w)
        workflows.append(w);helpers.append(h)
    historical_need(workflows==sorted(set(workflows)) and len(set(helpers))==10 and
                    set(workflows)|set(helpers)==set(paths) and not set(workflows)&set(helpers))
    return doc


def historical_join(doc, sources, license_raw):
    historical_need(type(sources) is dict and set(sources)=={r["path"] for r in doc["roles"]})
    def same(raw,row,native):
        return (type(raw) is bytes and len(raw)==row["bytes"] and R.digest(raw)==row["sha256"] and
                M.native("blob",raw)==row[native] and
                R.digest(b"blob "+str(len(raw)).encode("ascii")+b"\0"+raw)==row["nativeSha256"])
    old=doc["license"]["lf"]
    historical_need(type(license_raw) is bytes and len(license_raw)>old["bytes"] and b"\r" not in license_raw)
    prefix=license_raw[:old["bytes"]]
    # The current AGPL link correction is one exact positional inverse, not a
    # changed historical license or a general prefix normalization.
    if not same(prefix,old,"git"):
        corrected_lf={"bytes":62646,"sha256":"5979dc0a72d68a6f8d7e79f0b7a88b7d8fe7c9fa836377134b5acc2ba0adb306","git":"e69b2dc3d2056e17e99ff55a2b64055d152ba60a","nativeSha256":"989f6a62a9164db71e3241264d3db7d12b0fd69f2618fa129103b7173dc47b35"}
        corrected_crlf={"bytes":63409,"sha256":"648dd05caea7186e19917bba0faf145c446f45d6f18dbd2c0b2b61008d167777","git":"a966a1c94b2ffb03997dcef6d764d2b09e9b80b9","nativeSha256":"2e17c4970702f89acd75db005466d2f6fb0b9822b1c8c0fcb0fabd952105b7dc"}
        pos=464
        before_link=b"[GNU Affero General Public License text](LICENSE)"
        after_link=b"[GNU Affero General Public License text](LICENSES/AGPL-3.0.txt)"
        corrected=license_raw[:corrected_lf["bytes"]]
        historical_need(old["bytes"]==62632 and len(license_raw)>corrected_lf["bytes"]
                        and same(corrected,corrected_lf,"git")
                        and same(corrected.replace(b"\n",b"\r\n"),corrected_crlf,"git")
                        and corrected[pos:pos+len(after_link)]==after_link
                        and corrected.count(after_link)==1 and before_link not in corrected)
        prefix=corrected[:pos]+before_link+corrected[pos+len(after_link):]
    historical_need(same(prefix,old,"git") and same(prefix.replace(b"\n",b"\r\n"),doc["license"]["crlf"],"git"))
    for row in doc["roles"]:
        historical_need(same(sources[row["path"]],row,"nativeSha1"))
    for relation in doc["relations"]:
        w,h=relation["workflow"],relation["helper"]
        workflow=sources[w].decode("utf-8","strict")
        helper=sources[h].decode("utf-8","strict")
        trigger='"on":\n  push:\n    branches:\n      - main\n    paths:\n      - '+repr(w)+'\n\n'
        historical_need(workflow.count(trigger)==1 and h.rsplit("/",1)[1] in workflow)
        historical_need(("GITHUB_WORKFLOW_REF" in helper and "GITHUB_EVENT_NAME" in helper) and
                        old["sha256"] in helper and doc["license"]["crlf"]["sha256"] in helper)


def leaves_for(doc, static):
    fixed = {row[0]: row[3] for row in static["fixed"]}
    excluded = {row[0]: row[3] for row in static["excluded"]}
    return {p: (mode, "blob", fixed.get(p, excluded.get(p, M.native("blob", p.encode("ascii")))))
            for p, mode, _ in doc["rows"]}


def synthetic_tree(leaves):
    children = {"": []}
    native = dict(leaves)
    for p, (mode, role, oid) in leaves.items():
        parent, _, name = p.rpartition("/")
        children.setdefault(parent, []).append((name.encode("ascii"), mode, oid))
        while parent:
            children.setdefault(parent, [])
            parent = parent.rpartition("/")[0]
    for folder in sorted((p for p in children if p), key=lambda p: (-p.count("/"), p)):
        oid = M.canonical_tree(children[folder])
        native[folder] = ("040000", "tree", oid)
        parent, _, name = folder.rpartition("/")
        children[parent].append((name.encode("ascii"), "040000", oid))
    root = M.canonical_tree(children[""])
    raw = b"".join((mode + " " + role + " " + oid + "\t" + path + "\0").encode("ascii")
                   for path, (mode, role, oid) in sorted(native.items()))
    return raw, root


def commit(root, parent=None):
    raw = ("tree " + root + "\n" +
           ("parent " + parent + "\n" if parent else "") +
           "author Route Fixture <route@example.invalid> 1 +0000\n"
           "committer Route Fixture <route@example.invalid> 1 +0000\n\n"
           "authored synthetic native route\n").encode("ascii")
    return raw, G.native_commit(raw)


def changed_path(leaves, path, value=b"changed synthetic original"):
    old = leaves[path]
    leaves[path] = (old[0], old[1], M.native("blob", value + path.encode("ascii")))


def shape(leaves):
    return [[p, leaves[p][0], leaves[p][1]] for p in sorted(leaves)]


COVERAGE_QA_ROUTE_ROLES = ('.github/workflows/flitz-coverage.yml', 'tools/ci/flitz_coverage_config.json', 'tools/ci/flitz_coverage_produce.py', 'tools/ci/flitz_coverage_validate.py', 'tools/ci/test_flitz_coverage_produce.py', 'tools/ci/test_flitz_coverage_validate.py')
COVERAGE_QA_PRIOR_TRANSITION = {'before_shape_sha256': 'b5a452931883ac64060621b826a74f76552db1fd4398157b32caac93f0c8e7aa', 'current_shape_sha256': '9293d03ddc3b7e8ad1f8404bb8d4a31c51a771d87bc5071b75295adfa5e7c677', 'added': ['docs/WORKLOAD_QUALIFICATION_PLAN.md'], 'removed': [], 'mode_changes': []}
COVERAGE_QA_PRIOR_POLICY_PIN = (246932, '8974d9e45ad7d2a552e1cc33747f55a95fda81e6a05e3af3f4a97904a1f3e8d2')
COVERAGE_QA_CURRENT_POLICY_PIN = (247757, '2191e563501d1ccf38d26d14cb16e9ce71589b569e8a3993e75bfced741f761a')


def coverage_qa_prior_route_policy(raw):
    historical_need(type(raw) is bytes and (len(raw), hashlib.sha256(raw).hexdigest()) == COVERAGE_QA_CURRENT_POLICY_PIN)
    doc = json.loads(raw)
    historical_need(doc["transition"] == {'before_shape_sha256': '9293d03ddc3b7e8ad1f8404bb8d4a31c51a771d87bc5071b75295adfa5e7c677', 'current_shape_sha256': '55d7fd46c84dbaf7a41906fd1e2da561dc024c2cb0be2aece11773cebddaed71', 'added': ['.github/workflows/flitz-coverage.yml', 'tools/ci/flitz_coverage_config.json', 'tools/ci/flitz_coverage_produce.py', 'tools/ci/flitz_coverage_validate.py', 'tools/ci/test_flitz_coverage_produce.py', 'tools/ci/test_flitz_coverage_validate.py'], 'removed': [], 'mode_changes': []})
    roles = set(COVERAGE_QA_ROUTE_ROLES)
    historical_need([row for row in doc["rows"] if row[0] in roles] ==
                    [[p, "100644", "OTHER_SELECTED"] for p in COVERAGE_QA_ROUTE_ROLES])
    doc["rows"] = [row for row in doc["rows"] if row[0] not in roles]
    doc["transition"] = copy.deepcopy(COVERAGE_QA_PRIOR_TRANSITION)
    prior = json.dumps(doc, indent=2, ensure_ascii=True).encode("ascii")
    historical_need((len(prior), hashlib.sha256(prior).hexdigest()) == COVERAGE_QA_PRIOR_POLICY_PIN)
    return prior


SUMMARY_QA_ROUTE_ROLES = ('tools/ci/flitz_coverage_summary.py', 'tools/ci/test_flitz_coverage_summary.py')
SUMMARY_QA_CURRENT_POLICY_PIN = (247768, '962302036bd514f7485bd45b9cd41e37ac5be4f4224403da8393039d052eba30')
SUMMARY_QA_PRIOR_POLICY_PIN = (247757, '2191e563501d1ccf38d26d14cb16e9ce71589b569e8a3993e75bfced741f761a')
SUMMARY_QA_TRANSITION = {'before_shape_sha256': '55d7fd46c84dbaf7a41906fd1e2da561dc024c2cb0be2aece11773cebddaed71', 'current_shape_sha256': 'acce0e35b7b131efa60ce38d28e611d6aa759ab6f5c66d071b282b826a8eab24', 'added': ['tools/ci/flitz_coverage_summary.py', 'tools/ci/test_flitz_coverage_summary.py'], 'removed': [], 'mode_changes': []}
SUMMARY_QA_PRIOR_TRANSITION = {'before_shape_sha256': '9293d03ddc3b7e8ad1f8404bb8d4a31c51a771d87bc5071b75295adfa5e7c677', 'current_shape_sha256': '55d7fd46c84dbaf7a41906fd1e2da561dc024c2cb0be2aece11773cebddaed71', 'added': ['.github/workflows/flitz-coverage.yml', 'tools/ci/flitz_coverage_config.json', 'tools/ci/flitz_coverage_produce.py', 'tools/ci/flitz_coverage_validate.py', 'tools/ci/test_flitz_coverage_produce.py', 'tools/ci/test_flitz_coverage_validate.py'], 'removed': [], 'mode_changes': []}


def summary_qa_prior_route_policy(raw):
    historical_need(type(raw) is bytes and (len(raw), hashlib.sha256(raw).hexdigest())
                    == SUMMARY_QA_CURRENT_POLICY_PIN)
    doc = json.loads(raw)
    historical_need(doc["transition"] == SUMMARY_QA_TRANSITION)
    roles = set(SUMMARY_QA_ROUTE_ROLES)
    historical_need([row for row in doc["rows"] if row[0] in roles] ==
                    [[p, "100644", "OTHER_SELECTED"] for p in SUMMARY_QA_ROUTE_ROLES])
    doc["rows"] = [row for row in doc["rows"] if row[0] not in roles]
    doc["transition"] = copy.deepcopy(SUMMARY_QA_PRIOR_TRANSITION)
    prior = json.dumps(doc, indent=2, ensure_ascii=True).encode("ascii")
    historical_need((len(prior), hashlib.sha256(prior).hexdigest()) == SUMMARY_QA_PRIOR_POLICY_PIN)
    return prior


class RouteTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.coverage_doc = json.loads(POLICY)
        cls.historical_policy = coverage_qa_prior_route_policy(POLICY)
        cls.doc = json.loads(cls.historical_policy)
        cls.static = json.loads(STATIC)
        cls.base = leaves_for(cls.doc, cls.static)
        cls.docs = [p for p, _, r in cls.doc["rows"] if r == "DOC_ONLY"]
        cls.material = next(p for p, _, r in cls.doc["rows"] if r == "MATERIAL"
                            and p not in {x[0] for x in cls.static["fixed"]})
        cls.other = next(p for p, _, r in cls.doc["rows"] if r == "OTHER_SELECTED")
        cls.policy_role = R.POLICY_ROLE
        cls.gate_role = "tools/ci/clang_public_push_gate.py"
        cls.fixed = cls.static["fixed"][0][0]
        cls.excluded = cls.static["excluded"][0][0]

    def classify(self, current, previous=None, doc=None, *, changed=None,
                 current_tree=None, before_tree=None, wrong_parent=False, bad_head=False,
                 static_raw=None, require_automatic=False):
        if previous is None:
            previous = self.base
        cr, ct = synthetic_tree(current)
        pr, pt = synthetic_tree(previous)
        pc, ph = commit(pt)
        cc, ch = commit(ct, "1"*40 if wrong_parent else ph)
        if changed is None:
            changed = b"".join(p.encode("ascii")+b"\0" for p in sorted(
                p for p in set(current)|set(previous) if current.get(p)!=previous.get(p)))
        return R.classify(cc, pc, "2"*40 if bad_head else ch, ph, changed,
                          cr if current_tree is None else current_tree,
                          pr if before_tree is None else before_tree,
                          STATIC if static_raw is None else static_raw,
                          self.historical_policy if doc is None else encode(doc), M, G, require_automatic=require_automatic)

    def rejected(self, reason, action):
        with self.assertRaises(G.PushHold) as caught:
            action()
        self.assertEqual(caught.exception.reason, reason)

    def content_change(self, *paths):
        current = dict(self.base)
        for p in paths:
            changed_path(current, p)
        return current

    def transition_doc(self, current, previous):
        doc = copy.deepcopy(self.doc)
        old_roles = {p: role for p, _, role in doc["rows"]}
        doc["rows"] = [[p, current[p][0], old_roles.get(p, "OTHER_SELECTED")]
                       for p in sorted(current)]
        doc["transition"] = {
            "before_shape_sha256": R.digest(R.shape_bytes(shape(previous))),
            "current_shape_sha256": R.digest(R.shape_bytes(shape(current))),
            "added": sorted(set(current)-set(previous)),
            "removed": sorted(set(previous)-set(current)),
            "mode_changes": [[p, previous[p][0],current[p][0]] for p in sorted(set(previous)&set(current))
                             if previous[p][0]!=current[p][0]],
        }
        changed_path(current, self.policy_role)
        return doc

    def historical_workload_plan_v64(self):
        doc = copy.deepcopy(self.doc)
        static = copy.deepcopy(self.static)
        path = 'docs/WORKLOAD_QUALIFICATION_PLAN.md'
        self.assertIn([path, "100644", "OTHER_SELECTED"], doc["rows"])
        self.assertEqual(self.doc["transition"]["added"], [path])
        self.assertNotIn(path, {row[0] for row in static["material"]})
        doc["rows"].remove([path, "100644", "OTHER_SELECTED"])
        doc["transition"] = {'before_shape_sha256': '1548819b8f24b84ee2a3e377837a803081e5ea774f2afa4b1dba923b622c0681', 'current_shape_sha256': 'b5a452931883ac64060621b826a74f76552db1fd4398157b32caac93f0c8e7aa', 'added': ['tests/test_grouped_mixed1024_continuity_r2.cpp'], 'removed': [], 'mode_changes': []}
        self.assertEqual(R.digest(R.shape_bytes(shape(leaves_for(doc, static)))),
                         'b5a452931883ac64060621b826a74f76552db1fd4398157b32caac93f0c8e7aa')
        self.assertEqual(hashlib.sha256(json.dumps(doc, indent=2, ensure_ascii=True).encode("ascii")).hexdigest(),
                         '0c3a2058f33b86b806e0b342a851271130a3200d8588349663c9208458d88916')
        return doc, static

    def historical_grouped_mixed_v63(self):
        doc, static = self.historical_workload_plan_v64()
        path = 'tests/test_grouped_mixed1024_continuity_r2.cpp'
        self.assertIn([path, "100644", "MATERIAL"], doc["rows"])
        self.assertEqual(static["schema"], "flitz-fs-clang-l0-material-enrollment-v58")
        static["schema"] = "flitz-fs-clang-l0-material-enrollment-v57"
        self.assertEqual(static["configuration"].pop('native_grouped_mixed1024_r2_additions'), [[path, "potential-TU"]])
        for roster in ("material", "conventional"):
            self.assertEqual(sum(row[0] == path for row in static[roster]), 1)
            static[roster] = [row for row in static[roster] if row[0] != path]
        doc["rows"].remove([path, "100644", "MATERIAL"])
        doc["transition"] = {'before_shape_sha256': 'afc763c76fa8d76df04cd5348b11fbdcb9ed804aacaee15f7ac4e595f3ec6f8a', 'current_shape_sha256': '1548819b8f24b84ee2a3e377837a803081e5ea774f2afa4b1dba923b622c0681', 'added': ['.github/workflows/flitz-clean-win32-ready-go-root-pair-metadata-r0.yml', 'tools/ci/flitz_clean_win32_ready_go_root_pair_metadata_actor_r0.ps1', 'tools/ci/flitz_clean_win32_ready_go_root_pair_real_class_r0.ps1', 'tools/ci/flitz_clean_win32_ready_go_root_pair_real_class_r0_fixtures.json', 'tools/ci/test_flitz_clean_win32_ready_go_root_pair_real_class_r0.ps1'], 'removed': [], 'mode_changes': []}
        self.assertEqual(R.digest(R.shape_bytes(shape(leaves_for(doc, static)))),
                         doc["transition"]["current_shape_sha256"])
        return doc, static

    def historical_root_pair_metadata_v62(self):
        doc, static = self.historical_grouped_mixed_v63()
        paths = {
            '.github/workflows/flitz-clean-win32-ready-go-root-pair-metadata-r0.yml',
            'tools/ci/flitz_clean_win32_ready_go_root_pair_metadata_actor_r0.ps1',
            'tools/ci/flitz_clean_win32_ready_go_root_pair_real_class_r0.ps1',
            'tools/ci/flitz_clean_win32_ready_go_root_pair_real_class_r0_fixtures.json',
            'tools/ci/test_flitz_clean_win32_ready_go_root_pair_real_class_r0.ps1',
        }
        for path in paths:
            self.assertIn([path, "100644", "OTHER_SELECTED"], doc["rows"])
            self.assertNotIn(path, {row[0] for row in static["material"]})
        doc["rows"] = [row for row in doc["rows"] if row[0] not in paths]
        doc["transition"] = {
            "before_shape_sha256": "e1396fd5dd4ab0b1cb0f15ef85e1e758bccdc0c8a692b1df24867744cf20708a",
            "current_shape_sha256": "afc763c76fa8d76df04cd5348b11fbdcb9ed804aacaee15f7ac4e595f3ec6f8a",
            "added": [
                ".github/workflows/flitz-clean-win32-ready-go-root-pair-coff-r0.yml",
                "clean_product/p1_ready_go_native_borrow_gateway_r0_entry_test.cpp",
                "tools/ci/flitz_clean_win32_ready_go_root_pair_coff_r0.ps1",
                "tools/ci/flitz_clean_win32_ready_go_root_pair_coff_r0_fixtures.json",
                "tools/ci/test_flitz_clean_win32_ready_go_root_pair_coff_r0.ps1"
            ],
            "removed": [],
            "mode_changes": []
        }
        return doc, static

    def historical_new17_gateway_v61(self):
        doc, static = self.historical_root_pair_metadata_v62()
        material = {path for path, _ in M.CLEAN_PRODUCT_P1_READY_GO_GATEWAY_ENTRY_R0_ADDITIONS}
        self.assertEqual(material, {
            "clean_product/p1_ready_go_native_borrow_gateway_r0_entry_test.cpp",
        })
        other = {
            ".github/workflows/flitz-clean-win32-ready-go-root-pair-coff-r0.yml",
            "tools/ci/flitz_clean_win32_ready_go_root_pair_coff_r0.ps1",
            "tools/ci/flitz_clean_win32_ready_go_root_pair_coff_r0_fixtures.json",
            "tools/ci/test_flitz_clean_win32_ready_go_root_pair_coff_r0.ps1",
        }
        for path in material:
            self.assertIn([path, "100644", "MATERIAL"], doc["rows"])
        for path in other:
            self.assertIn([path, "100644", "OTHER_SELECTED"], doc["rows"])
        for key in ("material", "conventional"):
            self.assertEqual(sum(row[0] in material for row in static[key]), len(material))
            static[key] = [row for row in static[key] if row[0] not in material]
        del static["configuration"]["clean_product_p1_ready_go_gateway_entry_r0_additions"]
        static["schema"] = "flitz-fs-clang-l0-material-enrollment-v56"
        doc["rows"] = [row for row in doc["rows"] if row[0] not in material | other]
        doc["transition"] = {
            "before_shape_sha256": "f9824f84da54fc6d1110be26edfd8acbc07f978573103b7b4d08e92ca6cdff7a",
            "current_shape_sha256": "e1396fd5dd4ab0b1cb0f15ef85e1e758bccdc0c8a692b1df24867744cf20708a",
            "added": [
                ".github/workflows/flitz-clean-win32-ready-go-gateway-compile-only.yml",
                "clean_product/p1_ready_go_fixture17_authority_r0.hpp",
                "clean_product/p1_ready_go_fixture17_authority_r0_tests.cpp",
                "clean_product/p1_ready_go_native_borrow_gateway_r0_compile_only.cpp",
                "tools/ci/flitz_clean_win32_ready_go_gateway_compile_only_r0.ps1",
            ],
            "removed": [],
            "mode_changes": [],
        }
        return doc, static

    def historical_cfapi_failed_completion_v60(self):
        doc, static = self.historical_new17_gateway_v61()
        material = {path for path, _ in M.CLEAN_PRODUCT_P1_READY_GO_FIXTURE17_GATEWAY_R0_ADDITIONS}
        self.assertEqual(material, {
            "clean_product/p1_ready_go_fixture17_authority_r0.hpp",
            "clean_product/p1_ready_go_fixture17_authority_r0_tests.cpp",
            "clean_product/p1_ready_go_native_borrow_gateway_r0_compile_only.cpp",
        })
        other = {
            ".github/workflows/flitz-clean-win32-ready-go-gateway-compile-only.yml",
            "tools/ci/flitz_clean_win32_ready_go_gateway_compile_only_r0.ps1",
        }
        for path in material:
            self.assertIn([path, "100644", "MATERIAL"], doc["rows"])
        for path in other:
            self.assertIn([path, "100644", "OTHER_SELECTED"], doc["rows"])
        for key in ("material", "conventional"):
            self.assertEqual(sum(row[0] in material for row in static[key]), len(material))
            static[key] = [row for row in static[key] if row[0] not in material]
        del static["configuration"]["clean_product_p1_ready_go_fixture17_gateway_r0_additions"]
        static["schema"] = "flitz-fs-clang-l0-material-enrollment-v55"
        doc["rows"] = [row for row in doc["rows"] if row[0] not in material | other]
        doc["transition"] = {
            "before_shape_sha256": "2aae7ddd096e956d144c0cf3afc2271a23f2a48adc3a82a809f9f6710eefb935",
            "current_shape_sha256": "f9824f84da54fc6d1110be26edfd8acbc07f978573103b7b4d08e92ca6cdff7a",
            "added": [
                "src/clean_cfapi_failed_completion_r0.hpp",
                "tests/test_clean_cfapi_failed_completion_r0.cpp",
            ],
            "removed": [],
            "mode_changes": [],
        }
        return doc, static

    def historical_cfapi_link_class_v59(self):
        doc, static = self.historical_cfapi_failed_completion_v60()
        material = {path for path, _ in M.CLEAN_CFAPI_FAILED_COMPLETION_R0_ADDITIONS}
        self.assertEqual(material, {
            "src/clean_cfapi_failed_completion_r0.hpp",
            "tests/test_clean_cfapi_failed_completion_r0.cpp",
        })
        for path in material:
            self.assertIn([path, "100644", "MATERIAL"], doc["rows"])
        for key in ("material", "conventional"):
            self.assertEqual(sum(row[0] in material for row in static[key]), len(material))
            static[key] = [row for row in static[key] if row[0] not in material]
        del static["configuration"]["clean_cfapi_failed_completion_r0_additions"]
        static["schema"] = "flitz-fs-clang-l0-material-enrollment-v54"
        doc["rows"] = [row for row in doc["rows"] if row[0] not in material]
        doc["transition"] = {
            "before_shape_sha256": "ba4e9d1a15cf27ce1020d450dfc40dcfc460e0d7cf3959b1b59bb0b382b85582",
            "current_shape_sha256": "2aae7ddd096e956d144c0cf3afc2271a23f2a48adc3a82a809f9f6710eefb935",
            "added": [
                ".github/workflows/flitz-cfapi-link-class-census-r0.yml",
                "tools/ci/flitz_clean_cfapi_full_link_class_census_r0.ps1",
                "tools/ci/flitz_clean_cfapi_full_link_class_census_r0_contract.ps1",
                "tools/ci/testdata/flitz_clean_cfapi_full_link_class_census_r0_fixtures.json",
                "tools/ci/testdata/flitz_clean_cfapi_full_link_class_census_r0_name_class_fixtures.json",
            ],
            "removed": [],
            "mode_changes": [],
        }
        return doc, static

    def historical_cfapi_neutral_and_token_trace_v58(self):
        doc, static = self.historical_cfapi_link_class_v59()
        paths = [
            ".github/workflows/flitz-cfapi-link-class-census-r0.yml",
            "tools/ci/flitz_clean_cfapi_full_link_class_census_r0.ps1",
            "tools/ci/flitz_clean_cfapi_full_link_class_census_r0_contract.ps1",
            "tools/ci/testdata/flitz_clean_cfapi_full_link_class_census_r0_fixtures.json",
            "tools/ci/testdata/flitz_clean_cfapi_full_link_class_census_r0_name_class_fixtures.json",
        ]
        for path in paths:
            self.assertIn([path, "100644", "OTHER_SELECTED"], doc["rows"])
        doc["rows"] = [row for row in doc["rows"] if row[0] not in paths]
        doc["transition"] = {
            "before_shape_sha256": "ef20e5980b0a3d23775f45d3ec51eb7468740c5f74e6ffd24fe60cccdf5c13df",
            "current_shape_sha256": "ba4e9d1a15cf27ce1020d450dfc40dcfc460e0d7cf3959b1b59bb0b382b85582",
            "added": [
                ".github/workflows/flitz-cfapi-link-input-neutral-r0.yml",
                "tools/ci/flitz_clean_cfapi_full_link_input_metadata_r0.ps1",
                "tools/ci/flitz_clean_cfapi_full_link_input_metadata_r0_contract.ps1",
                "tools/ci/testdata/flitz_clean_cfapi_full_link_input_metadata_r0_graph.json",
                "tools/ci/testdata/flitz_clean_cfapi_full_link_input_metadata_r0_wire.json",
            ],
            "removed": [],
            "mode_changes": [],
        }
        return doc, static

    def historical_tracked_cfapi_same_held_v57(self):
        doc, static = self.historical_cfapi_neutral_and_token_trace_v58()
        paths = [
            ".github/workflows/flitz-cfapi-link-input-neutral-r0.yml",
            "tools/ci/flitz_clean_cfapi_full_link_input_metadata_r0.ps1",
            "tools/ci/flitz_clean_cfapi_full_link_input_metadata_r0_contract.ps1",
            "tools/ci/testdata/flitz_clean_cfapi_full_link_input_metadata_r0_graph.json",
            "tools/ci/testdata/flitz_clean_cfapi_full_link_input_metadata_r0_wire.json",
        ]
        for path in paths:
            self.assertIn([path, "100644", "OTHER_SELECTED"], doc["rows"])
        doc["rows"] = [row for row in doc["rows"] if row[0] not in paths]
        doc["transition"] = {
            "before_shape_sha256": "08a50595e16f4723f4f4d0f5c0ed5b7ec6cd5d4745e462802045ed0de336115a",
            "current_shape_sha256": "ef20e5980b0a3d23775f45d3ec51eb7468740c5f74e6ffd24fe60cccdf5c13df",
            "added": ["tools/ci/flitz_clean_cfapi_same_held_archive_relation_r0.ps1"],
            "removed": [],
            "mode_changes": [],
        }
        return doc, static

    def historical_product_operation_policy_v56(self):
        doc, static = self.historical_tracked_cfapi_same_held_v57()
        path = "tools/ci/flitz_clean_cfapi_same_held_archive_relation_r0.ps1"
        self.assertIn([path, "100644", "OTHER_SELECTED"], doc["rows"])
        doc["rows"] = [row for row in doc["rows"] if row[0] != path]
        doc["transition"] = {
            "before_shape_sha256": "bca26cd191de9d10e883a627f87520d802283adb56dea80719005cd794c6109e",
            "current_shape_sha256": "08a50595e16f4723f4f4d0f5c0ed5b7ec6cd5d4745e462802045ed0de336115a",
            "added": [
                "include/flitz/commerce/store_product_operation_policy_r0.hpp",
                "tests/store_product_operation_policy_r0_tests.cpp",
            ],
            "removed": [],
            "mode_changes": [],
        }
        return doc, static

    def historical_combined_record_lane_and_store_entitlement_v55(self):
        doc, static = self.historical_product_operation_policy_v56()
        material = {path for path, _ in M.CLEAN_STORE_PRODUCT_OPERATION_POLICY_R0_ADDITIONS}
        self.assertEqual(material, {
            "include/flitz/commerce/store_product_operation_policy_r0.hpp",
            "tests/store_product_operation_policy_r0_tests.cpp",
        })
        for path in material:
            self.assertIn([path, "100644", "MATERIAL"], doc["rows"])
        for key in ("material", "conventional"):
            self.assertEqual(sum(row[0] in material for row in static[key]), len(material))
            static[key] = [row for row in static[key] if row[0] not in material]
        del static["configuration"]["clean_store_product_operation_policy_r0_additions"]
        static["schema"] = "flitz-fs-clang-l0-material-enrollment-v53"
        doc["rows"] = [row for row in doc["rows"] if row[0] not in material]
        doc["transition"] = {
            "before_shape_sha256": "3af04f04060d0e48d98d0ac944a9723a6eced6c2c5076cb37912e87be6405abe",
            "current_shape_sha256": "bca26cd191de9d10e883a627f87520d802283adb56dea80719005cd794c6109e",
            "added": [
                "include/flitz/commerce/store_entitlement_adapter_r0.hpp",
                "research/common_cpu_block/owned_paid_record_lane_v1.cpp",
                "research/common_cpu_block/owned_paid_record_lane_v1.hpp",
                "research/common_cpu_block/test_owned_paid_record_lane_v1.cpp",
                "tests/store_entitlement_adapter_r0_tests.cpp",
                "tools/ci/flitz_clean_shipping_closure.py",
                "tools/ci/test_flitz_clean_shipping_closure.py",
            ],
            "removed": [],
            "mode_changes": [],
        }
        return doc, static

    def historical_cfapi_local_projection_v54(self):
        doc, static = self.historical_combined_record_lane_and_store_entitlement_v55()
        record = {path for path, _ in M.CLEAN_COMMON_CPU_PAID_RECORD_LANE_V1_ADDITIONS}
        entitlement = {path for path, _ in M.CLEAN_STORE_ENTITLEMENT_ADAPTER_R0_ADDITIONS}
        self.assertEqual(record, {
            "research/common_cpu_block/owned_paid_record_lane_v1.cpp",
            "research/common_cpu_block/owned_paid_record_lane_v1.hpp",
            "research/common_cpu_block/test_owned_paid_record_lane_v1.cpp",
        })
        self.assertEqual(entitlement, {
            "include/flitz/commerce/store_entitlement_adapter_r0.hpp",
            "tests/store_entitlement_adapter_r0_tests.cpp",
        })
        self.assertTrue(record.isdisjoint(entitlement))
        material = record | entitlement
        other = {"tools/ci/flitz_clean_shipping_closure.py",
                 "tools/ci/test_flitz_clean_shipping_closure.py"}
        for path in material:
            self.assertIn([path,"100644","MATERIAL"],doc["rows"])
        for path in other:
            self.assertIn([path,"100644","OTHER_SELECTED"],doc["rows"])
        for key in ("material", "conventional"):
            static[key] = [row for row in static[key] if row[0] not in material]
        del static["configuration"]["clean_common_cpu_paid_record_lane_v1_additions"]
        del static["configuration"]["clean_store_entitlement_adapter_r0_additions"]
        static["schema"] = "flitz-fs-clang-l0-material-enrollment-v52"
        doc["rows"] = [row for row in doc["rows"] if row[0] not in material | other]
        doc["transition"] = {'before_shape_sha256': '3b4d7fd4af31abad96f547c796f84f7309cc442ed10c9e0903e507e55cdc4115', 'current_shape_sha256': '3af04f04060d0e48d98d0ac944a9723a6eced6c2c5076cb37912e87be6405abe', 'added': ['.github/workflows/flitz-clean-cfapi-generation-r0-compile-only.yml', 'clean_product/p1_cfapi_local_projection_r0_callback.hpp', 'clean_product/p1_cfapi_local_projection_r0_compile_only.cpp', 'clean_product/p1_cfapi_local_projection_r0_fixture.hpp', 'clean_product/p1_cfapi_local_projection_r0_owners.hpp'], 'removed': [], 'mode_changes': []}
        return doc, static

    def historical_code_alert_counts_v53(self):
        doc, static = self.historical_cfapi_local_projection_v54()
        material = {path for path, _ in M.CLEAN_PRODUCT_P1_CFAPI_LOCAL_PROJECTION_R0_ADDITIONS}
        self.assertEqual(material, {
            "clean_product/p1_cfapi_local_projection_r0_callback.hpp",
            "clean_product/p1_cfapi_local_projection_r0_compile_only.cpp",
            "clean_product/p1_cfapi_local_projection_r0_fixture.hpp",
            "clean_product/p1_cfapi_local_projection_r0_owners.hpp",
        })
        workflow = ".github/workflows/flitz-clean-cfapi-generation-r0-compile-only.yml"
        for path in material:
            self.assertIn([path,"100644","MATERIAL"],doc["rows"])
        self.assertIn([workflow,"100644","OTHER_SELECTED"],doc["rows"])
        for key in ("material", "conventional"):
            static[key] = [row for row in static[key] if row[0] not in material]
        del static["configuration"]["clean_product_p1_cfapi_local_projection_r0_additions"]
        static["schema"] = "flitz-fs-clang-l0-material-enrollment-v51"
        doc["rows"] = [row for row in doc["rows"] if row[0] not in material | {workflow}]
        doc["transition"] = {'before_shape_sha256': '771c20242784af6396b820b2712083a91c255ca06be57417f345c66e44a39610', 'current_shape_sha256': '3b4d7fd4af31abad96f547c796f84f7309cc442ed10c9e0903e507e55cdc4115', 'added': ['.github/workflows/flitz-code-alert-counts.yml', 'tools/ci/flitz_code_alert_counts.py', 'tools/ci/test_flitz_code_alert_counts.py'], 'removed': [], 'mode_changes': []}
        return doc, static

    def historical_fake_publication_v52(self):
        doc, static = self.historical_code_alert_counts_v53()
        paths = {
            ".github/workflows/flitz-code-alert-counts.yml",
            "tools/ci/flitz_code_alert_counts.py",
            "tools/ci/test_flitz_code_alert_counts.py",
        }
        for path in paths:
            self.assertIn([path,"100644","OTHER_SELECTED"],doc["rows"])
        doc["rows"] = [row for row in doc["rows"] if row[0] not in paths]
        doc["transition"] = {'before_shape_sha256': '8a6c27bbcb34273673b021af09bce193796e2a663f15969ec27720209b99bbc5', 'current_shape_sha256': '771c20242784af6396b820b2712083a91c255ca06be57417f345c66e44a39610', 'added': ['clean_product/p1_clean_file_ui_fake_native_confirmation.hpp', 'clean_product/p1_clean_file_ui_fake_native_confirmation_tests.cpp', 'clean_product/restore_publication_r0.hpp', 'clean_product/restore_publication_r0_tests.cpp'], 'removed': [], 'mode_changes': []}
        return doc, static

    def historical_common_ruff_v51(self):
        doc, static = self.historical_fake_publication_v52()
        material = {path for path, _ in M.CLEAN_PRODUCT_P1_FAKE_PUBLICATION_MODELS_ADDITIONS}
        self.assertEqual(material, {
            "clean_product/p1_clean_file_ui_fake_native_confirmation.hpp",
            "clean_product/p1_clean_file_ui_fake_native_confirmation_tests.cpp",
            "clean_product/restore_publication_r0.hpp",
            "clean_product/restore_publication_r0_tests.cpp",
        })
        for path in material:
            self.assertIn([path,"100644","MATERIAL"],doc["rows"])
        for key in ("material", "conventional"):
            static[key] = [row for row in static[key] if row[0] not in material]
        del static["configuration"]["clean_product_p1_fake_publication_models_additions"]
        static["schema"] = "flitz-fs-clang-l0-material-enrollment-v50"
        doc["rows"] = [row for row in doc["rows"] if row[0] not in material]
        doc["transition"] = {'before_shape_sha256': 'ed540e6c4e103027d5c2260d0c3d83e5f948fbb149ff4624bbe67313d6c8b4c8', 'current_shape_sha256': '8a6c27bbcb34273673b021af09bce193796e2a663f15969ec27720209b99bbc5', 'added': ['.github/requirements/requirements-ruff-linux.txt', '.github/workflows/flitz-ruff.yml', '.ruff.toml', 'tools/ci/flitz_ruff_route.py', 'tools/ci/test_flitz_ruff_route.py'], 'removed': [], 'mode_changes': []}
        return doc, static

    def historical_file_confirmation_v50_before_ruff(self):
        doc, static = self.historical_common_ruff_v51()
        paths = {
            '.github/requirements/requirements-ruff-linux.txt',
            '.github/workflows/flitz-ruff.yml',
            '.ruff.toml',
            'tools/ci/flitz_ruff_route.py',
            'tools/ci/test_flitz_ruff_route.py',
        }
        for path in paths:
            self.assertIn([path,"100644","OTHER_SELECTED"],doc["rows"])
        doc["rows"] = [row for row in doc["rows"] if row[0] not in paths]
        doc["transition"] = {'before_shape_sha256': '3fb7d5b1027821c9d25b2123475d42764d26e93bdfdb4629686964e71a2ac424', 'current_shape_sha256': 'ed540e6c4e103027d5c2260d0c3d83e5f948fbb149ff4624bbe67313d6c8b4c8', 'added': ['clean_product/p1_clean_file_ui_independent_confirmation.hpp', 'clean_product/p1_clean_file_ui_independent_confirmation_tests.cpp'], 'removed': [], 'mode_changes': []}
        return doc, static

    def historical_borrow_no_child(self):
        doc, static = self.historical_file_confirmation_v50_before_ruff()
        material = {path for path, _ in M.CLEAN_PRODUCT_P1_FILE_CONFIRMATION_ADDITIONS}
        self.assertEqual(material, {
            "clean_product/p1_clean_file_ui_independent_confirmation.hpp",
            "clean_product/p1_clean_file_ui_independent_confirmation_tests.cpp",
        })
        for path in material:
            self.assertIn([path,"100644","MATERIAL"],doc["rows"])
        for key in ("material", "conventional"):
            static[key] = [row for row in static[key] if row[0] not in material]
        del static["configuration"]["clean_product_p1_file_confirmation_additions"]
        static["schema"] = "flitz-fs-clang-l0-material-enrollment-v49"
        doc["rows"] = [row for row in doc["rows"] if row[0] not in material]
        doc["transition"] = {'before_shape_sha256': '565e5e4b36e532c86cb75927478e495592da059ccdb41e8838ba7264e530deeb', 'current_shape_sha256': '3fb7d5b1027821c9d25b2123475d42764d26e93bdfdb4629686964e71a2ac424', 'added': ['.github/workflows/flitz-clean-win32-borrow-no-child-compile-only.yml', 'clean_product/p1_ready_go_borrow_aware_parent_owners.hpp', 'clean_product/p1_ready_go_borrow_aware_parent_owners_tests.cpp', 'clean_product/p1_ready_go_capture_owner_join.hpp', 'clean_product/p1_ready_go_capture_owner_join_tests.cpp', 'clean_product/p1_ready_go_native_borrow_no_child_controller.hpp', 'clean_product/p1_ready_go_native_borrow_no_child_controller_compile_only.cpp', 'clean_product/p1_ready_go_native_borrow_parent_preparation.hpp', 'clean_product/p1_ready_go_no_child_retirement.hpp', 'clean_product/p1_ready_go_no_child_retirement_tests.cpp'], 'removed': [], 'mode_changes': []}
        return doc, static

    def historical_fixed16_cow_reuse(self):
        doc, static = self.historical_borrow_no_child()
        material = {path for path, _ in M.CLEAN_PRODUCT_P1_BORROW_NO_CHILD_ADDITIONS}
        workflow = '.github/workflows/flitz-clean-win32-borrow-no-child-compile-only.yml'
        self.assertEqual(material, {
            'clean_product/p1_ready_go_borrow_aware_parent_owners.hpp',
            'clean_product/p1_ready_go_borrow_aware_parent_owners_tests.cpp',
            'clean_product/p1_ready_go_capture_owner_join.hpp',
            'clean_product/p1_ready_go_capture_owner_join_tests.cpp',
            'clean_product/p1_ready_go_native_borrow_no_child_controller.hpp',
            'clean_product/p1_ready_go_native_borrow_no_child_controller_compile_only.cpp',
            'clean_product/p1_ready_go_native_borrow_parent_preparation.hpp',
            'clean_product/p1_ready_go_no_child_retirement.hpp',
            'clean_product/p1_ready_go_no_child_retirement_tests.cpp',
        })
        self.assertIn([workflow,"100644","OTHER_SELECTED"],doc["rows"])
        for path in material:
            self.assertIn([path,"100644","MATERIAL"],doc["rows"])
        for key in ("material", "conventional"):
            static[key] = [row for row in static[key] if row[0] not in material]
        del static["configuration"]['clean_product_p1_borrow_no_child_additions']
        static["schema"] = "flitz-fs-clang-l0-material-enrollment-v48"
        doc["rows"] = [row for row in doc["rows"] if row[0] not in material | {workflow}]
        doc["transition"] = {'before_shape_sha256': '184fe98e5a39556c1a07c002e28861d3bccfdc90053fc03de3832b97214418c0', 'current_shape_sha256': '565e5e4b36e532c86cb75927478e495592da059ccdb41e8838ba7264e530deeb', 'added': ['research/fs_page_grouping/fixed16_cow_reuse_r0.hpp', 'research/fs_page_grouping/fixed16_cow_reuse_r0_tests.cpp'], 'removed': [], 'mode_changes': []}
        return doc, static

    def historical_clean_ui_receipt(self):
        doc, static = self.historical_fixed16_cow_reuse()
        material = {path for path, _ in M.CLEAN_FS_FIXED16_COW_REUSE_ADDITIONS}
        self.assertEqual(material, {
            "research/fs_page_grouping/fixed16_cow_reuse_r0.hpp",
            "research/fs_page_grouping/fixed16_cow_reuse_r0_tests.cpp",
        })
        for path in material:
            self.assertIn([path,"100644","MATERIAL"],doc["rows"])
        for key in ("material", "conventional"):
            static[key] = [row for row in static[key] if row[0] not in material]
        del static["configuration"]["clean_fs_fixed16_cow_reuse_additions"]
        static["schema"] = "flitz-fs-clang-l0-material-enrollment-v47"
        doc["rows"] = [row for row in doc["rows"] if row[0] not in material]
        doc["transition"] = {'before_shape_sha256': '8dea4443a128aab0b4c49468233c0d0e2d44c56c2c007f7f22524da135d804d1', 'current_shape_sha256': '184fe98e5a39556c1a07c002e28861d3bccfdc90053fc03de3832b97214418c0', 'added': ['clean_product/p1_clean_file_ui_cli_receipt.hpp', 'clean_product/p1_clean_file_ui_cli_receipt_tests.cpp'], 'removed': [], 'mode_changes': []}
        return doc, static

    def historical_clean_file_ui(self):
        doc, static = self.historical_clean_ui_receipt()
        material = {path for path, _ in M.CLEAN_PRODUCT_P1_CLEAN_FILE_UI_RECEIPT_BRIDGE_ADDITIONS}
        self.assertEqual(material, {
            "clean_product/p1_clean_file_ui_cli_receipt.hpp",
            "clean_product/p1_clean_file_ui_cli_receipt_tests.cpp",
        })
        for path in material:
            self.assertIn([path,"100644","MATERIAL"],doc["rows"])
        for key in ("material", "conventional"):
            static[key] = [row for row in static[key] if row[0] not in material]
        del static["configuration"]["clean_product_p1_clean_file_ui_receipt_bridge_additions"]
        static["schema"] = "flitz-fs-clang-l0-material-enrollment-v46"
        doc["rows"] = [row for row in doc["rows"] if row[0] not in material]
        doc["transition"] = {'before_shape_sha256': '7905cba508497663192ce8fa3e466da8d2ae99134da41590b33d8b780cc95b7e', 'current_shape_sha256': '8dea4443a128aab0b4c49468233c0d0e2d44c56c2c007f7f22524da135d804d1', 'added': ['clean_product/p1_clean_file_ui_presenter.hpp', 'clean_product/p1_clean_file_ui_presenter_tests.cpp'], 'removed': [], 'mode_changes': []}
        return doc, static

    def historical_parent_capture(self):
        doc, static = self.historical_clean_file_ui()
        material = {path for path, _ in M.CLEAN_PRODUCT_P1_CLEAN_FILE_UI_FIXTURE_ADDITIONS}
        self.assertEqual(material, {
            "clean_product/p1_clean_file_ui_presenter.hpp",
            "clean_product/p1_clean_file_ui_presenter_tests.cpp",
        })
        for path in material:
            self.assertIn([path,"100644","MATERIAL"],doc["rows"])
        for key in ("material", "conventional"):
            static[key] = [row for row in static[key] if row[0] not in material]
        del static["configuration"]["clean_product_p1_clean_file_ui_fixture_additions"]
        static["schema"] = "flitz-fs-clang-l0-material-enrollment-v45"
        doc["rows"] = [row for row in doc["rows"] if row[0] not in material]
        doc["transition"] = {'before_shape_sha256': 'e57b59542514ced5c10bfe97dd1269e0d891cecc20ffac31c0e18737d8125396', 'current_shape_sha256': '7905cba508497663192ce8fa3e466da8d2ae99134da41590b33d8b780cc95b7e', 'added': ['.github/workflows/flitz-clean-win32-parent-capture-compile-only.yml', 'clean_product/p1_ready_go_capture_lifecycle.hpp', 'clean_product/p1_ready_go_capture_lifecycle_tests.cpp', 'clean_product/p1_ready_go_capture_pipe_shape.hpp', 'clean_product/p1_ready_go_capture_pipe_shape_tests.cpp', 'clean_product/p1_ready_go_parent_contract.hpp', 'clean_product/p1_ready_go_parent_contract_tests.cpp', 'clean_product/p1_ready_go_parent_native_capture.hpp', 'clean_product/p1_ready_go_parent_native_capture_compile_only.cpp', 'clean_product/p1_ready_go_parent_native_launch.hpp', 'clean_product/p1_ready_go_parent_native_launch_compile_only.cpp'], 'removed': [], 'mode_changes': []}
        return doc, static

    def historical_common_cmake(self):
        doc, static = self.historical_parent_capture()
        material = {path for path, _ in M.CLEAN_PRODUCT_P1_PARENT_CAPTURE_COMPILE_ADDITIONS}
        self.assertEqual(material, {
            "clean_product/p1_ready_go_capture_lifecycle.hpp",
            "clean_product/p1_ready_go_capture_lifecycle_tests.cpp",
            "clean_product/p1_ready_go_capture_pipe_shape.hpp",
            "clean_product/p1_ready_go_capture_pipe_shape_tests.cpp",
            "clean_product/p1_ready_go_parent_contract.hpp",
            "clean_product/p1_ready_go_parent_contract_tests.cpp",
            "clean_product/p1_ready_go_parent_native_capture.hpp",
            "clean_product/p1_ready_go_parent_native_capture_compile_only.cpp",
            "clean_product/p1_ready_go_parent_native_launch.hpp",
            "clean_product/p1_ready_go_parent_native_launch_compile_only.cpp",
        })
        workflow = ".github/workflows/flitz-clean-win32-parent-capture-compile-only.yml"
        for path in material:
            self.assertIn([path,"100644","MATERIAL"],doc["rows"])
        self.assertIn([workflow,"100644","OTHER_SELECTED"],doc["rows"])
        for key in ("material", "conventional"):
            static[key] = [row for row in static[key] if row[0] not in material]
        del static["configuration"]["clean_product_p1_parent_capture_compile_additions"]
        static["schema"] = "flitz-fs-clang-l0-material-enrollment-v44"
        doc["rows"] = [row for row in doc["rows"] if row[0] not in material | {workflow}]
        doc["transition"] = {
            "before_shape_sha256": "26867c391f41852d16dae795017c2513f3a72eb0616de70ac3b53ac4f784d5bd",
            "current_shape_sha256": "e57b59542514ced5c10bfe97dd1269e0d891cecc20ffac31c0e18737d8125396",
            "added": [
                ".github/requirements/requirements-cmake-lint-linux.txt",
                ".github/workflows/flitz-cmake-lint.yml",
                "tools/ci/flitz_cmake_lint_route.py",
                "tools/ci/test_flitz_cmake_lint_route.py",
            ],
            "removed": [], "mode_changes": [],
        }
        return doc, static

    def historical_ready_go(self):
        doc, static = self.historical_common_cmake()
        paths = {
            ".github/requirements/requirements-cmake-lint-linux.txt",
            ".github/workflows/flitz-cmake-lint.yml",
            "tools/ci/flitz_cmake_lint_route.py",
            "tools/ci/test_flitz_cmake_lint_route.py",
        }
        for path in paths:
            self.assertIn([path,"100644","OTHER_SELECTED"],doc["rows"])
        doc["rows"] = [row for row in doc["rows"] if row[0] not in paths]
        doc["transition"] = {
            "before_shape_sha256": "8c7ef3e615a9e9a1f5f3bf5aeb36994c2d9eb3591c0b7f4587c6dd79508ca25c",
            "current_shape_sha256": "26867c391f41852d16dae795017c2513f3a72eb0616de70ac3b53ac4f784d5bd",
            "added": [
                ".github/workflows/flitz-clean-win32-ready-go-compile-only.yml",
                "clean_product/p1_ready_go_fixture_paths.hpp",
                "clean_product/p1_ready_go_fixture_paths_tests.cpp",
                "clean_product/p1_ready_go_native_token.hpp",
                "clean_product/windows_file_cli_ready_go_test.cpp",
            ],
            "removed": [], "mode_changes": [],
        }
        return doc, static

    def historical_zizmor(self):
        doc, static = self.historical_ready_go()
        material = {path for path, _ in M.CLEAN_PRODUCT_P1_READY_GO_TEST_ADDITIONS}
        self.assertEqual(material, {
            "clean_product/p1_ready_go_fixture_paths.hpp",
            "clean_product/p1_ready_go_fixture_paths_tests.cpp",
            "clean_product/p1_ready_go_native_token.hpp",
            "clean_product/windows_file_cli_ready_go_test.cpp",
        })
        workflow = ".github/workflows/flitz-clean-win32-ready-go-compile-only.yml"
        for path in material:
            self.assertIn([path,"100644","MATERIAL"],doc["rows"])
        self.assertIn([workflow,"100644","OTHER_SELECTED"],doc["rows"])
        for key in ("material", "conventional"):
            static[key] = [row for row in static[key] if row[0] not in material]
        del static["configuration"]["clean_product_p1_ready_go_test_additions"]
        static["schema"] = "flitz-fs-clang-l0-material-enrollment-v43"
        doc["rows"] = [row for row in doc["rows"] if row[0] not in material | {workflow}]
        doc["transition"] = {
            "before_shape_sha256": "52bcfb6679d9b4397237ddc0ee27f9e82f8900ecdceba2fbc6e531a19aaae16f",
            "current_shape_sha256": "8c7ef3e615a9e9a1f5f3bf5aeb36994c2d9eb3591c0b7f4587c6dd79508ca25c",
            "added": [
                ".github/requirements/requirements-zizmor-linux.txt",
                ".github/workflows/flitz-workflow-security.yml",
                "tools/ci/flitz_zizmor_scope.py",
                "tools/ci/test_flitz_zizmor_scope.py",
            ],
            "removed": [], "mode_changes": [],
        }
        return doc, static

    def historical_fixed16_grouping(self):
        doc, static = self.historical_zizmor()
        paths = {
            ".github/requirements/requirements-zizmor-linux.txt",
            ".github/workflows/flitz-workflow-security.yml",
            "tools/ci/flitz_zizmor_scope.py",
            "tools/ci/test_flitz_zizmor_scope.py",
        }
        for path in paths:
            self.assertIn([path,"100644","OTHER_SELECTED"],doc["rows"])
        doc["rows"] = [row for row in doc["rows"] if row[0] not in paths]
        doc["transition"] = {
            "before_shape_sha256": "811152f32ea97a0f6bb411a509e0744bef650886047ad188235dccc513dbbded",
            "current_shape_sha256": "52bcfb6679d9b4397237ddc0ee27f9e82f8900ecdceba2fbc6e531a19aaae16f",
            "added": [
                "research/fs_page_grouping/CMakeLists.txt",
                "research/fs_page_grouping/README.md",
                "research/fs_page_grouping/fixed16_grouping_r0.hpp",
                "research/fs_page_grouping/fixed16_grouping_r0_tests.cpp",
            ],
            "removed": [], "mode_changes": [],
        }
        return doc, static

    def historical_wack(self):
        doc, static = self.historical_fixed16_grouping()
        material = {path for path, _ in M.CLEAN_FS_FIXED16_GROUPING_ADDITIONS}
        self.assertEqual(material, {
            "research/fs_page_grouping/CMakeLists.txt",
            "research/fs_page_grouping/fixed16_grouping_r0.hpp",
            "research/fs_page_grouping/fixed16_grouping_r0_tests.cpp",
        })
        readme = "research/fs_page_grouping/README.md"
        for path in material:
            self.assertIn([path,"100644","MATERIAL"],doc["rows"])
        self.assertIn([readme,"100644","OTHER_SELECTED"],doc["rows"])
        for key in ("material", "conventional", "cmake"):
            static[key] = [row for row in static[key] if row[0] not in material]
        del static["configuration"]["clean_fs_fixed16_grouping_additions"]
        static["schema"] = "flitz-fs-clang-l0-material-enrollment-v42"
        doc["rows"] = [row for row in doc["rows"] if row[0] not in material | {readme}]
        doc["transition"] = {
            "before_shape_sha256": "82f4a9a1861b8f33d28eca251faed1bc480ff6a746f346294738af26f4e3b0b5",
            "current_shape_sha256": "811152f32ea97a0f6bb411a509e0744bef650886047ad188235dccc513dbbded",
            "added": [
                "docs/STORE_WACK_READINESS.md",
                "tools/ci/flitz_store_wack_metadata.ps1",
                "tools/ci/flitz_store_wack_preflight.py",
                "tools/ci/test_flitz_store_wack_preflight.py",
            ],
            "removed": [], "mode_changes": [],
        }
        return doc, static

    def historical_common_cpu_block(self):
        doc, static = self.historical_wack()
        roles = {
            "docs/STORE_WACK_READINESS.md": "DOC_ONLY",
            "tools/ci/flitz_store_wack_metadata.ps1": "OTHER_SELECTED",
            "tools/ci/flitz_store_wack_preflight.py": "OTHER_SELECTED",
            "tools/ci/test_flitz_store_wack_preflight.py": "OTHER_SELECTED",
        }
        for path, role in roles.items():
            self.assertIn([path,"100644",role],doc["rows"])
        doc["rows"] = [row for row in doc["rows"] if row[0] not in roles]
        added = sorted({path for path, _ in M.CLEAN_COMMON_CPU_BLOCK_ADDITIONS} |
                       {"research/common_cpu_block/README.md"})
        self.assertEqual(len(added),39)
        doc["transition"] = {
            "before_shape_sha256": "bf98ca465469c39bd5433aad5ace32b826fef0acfc54a80d289ac01ddffd15c5",
            "current_shape_sha256": "82f4a9a1861b8f33d28eca251faed1bc480ff6a746f346294738af26f4e3b0b5",
            "added": added, "removed": [], "mode_changes": [],
        }
        return doc, static

    def historical_p1_runtime_models(self):
        doc, static = self.historical_common_cpu_block()
        material = {path for path, _ in M.CLEAN_COMMON_CPU_BLOCK_ADDITIONS}
        self.assertEqual(sorted(material), [
            "research/common_cpu_block/CMakeLists.txt",
            "research/common_cpu_block/block_codec_v1.cpp",
            "research/common_cpu_block/block_codec_v1.hpp",
            "research/common_cpu_block/block_codec_v1_fast_nomatch.hpp",
            "research/common_cpu_block/block_codec_v1_fast_nomatch_tests.cpp",
            "research/common_cpu_block/block_codec_v1_public_consumer.cpp",
            "research/common_cpu_block/block_codec_v1_test_fixtures.hpp",
            "research/common_cpu_block/block_codec_v1_tests.cpp",
            "research/common_cpu_block/block_codec_v1_wire.hpp",
            "research/decimal_lane/adaptive_context/adaptive_context_frame.hpp",
            "research/decimal_lane/adaptive_context/adaptive_context_oracle.hpp",
            "research/decimal_lane/adaptive_context/adaptive_context_reference.hpp",
            "research/decimal_lane/adaptive_context/phrase_dependency_profile.hpp",
            "research/decimal_lane/context_rank/context_rank_frame.hpp",
            "research/decimal_lane/context_rank/context_rank_frame_oracle.hpp",
            "research/decimal_lane/context_rank/context_rank_oracle.hpp",
            "research/decimal_lane/context_rank/context_rank_reference.hpp",
            "research/decimal_lane/context_rank/cr_jl_oracle.hpp",
            "research/decimal_lane/context_rank/cr_jl_reference.hpp",
            "research/decimal_lane/context_rank/cr_jl_types.hpp",
            "research/decimal_lane/context_rank/cr_joint_literal_frame.hpp",
            "research/decimal_lane/context_rank/cr_joint_literal_frame_oracle.hpp",
            "research/decimal_lane/context_rank/cr_joint_residual_frame.hpp",
            "research/decimal_lane/context_rank/cr_joint_residual_frame_oracle.hpp",
            "research/decimal_lane/context_rank/cr_joint_residual_oracle.hpp",
            "research/decimal_lane/context_rank/cr_joint_residual_reference.hpp",
            "research/decimal_lane/context_rank/cr_joint_schedule_frame.hpp",
            "research/decimal_lane/context_rank/cr_joint_schedule_frame_oracle.hpp",
            "research/decimal_lane/context_rank/cr_joint_schedule_oracle.hpp",
            "research/decimal_lane/context_rank/cr_joint_schedule_reference.hpp",
            "research/decimal_lane/context_rank/cr_joint_tail_frame.hpp",
            "research/decimal_lane/context_rank/cr_joint_tail_frame_oracle.hpp",
            "research/decimal_lane/context_rank/cr_jt_oracle.hpp",
            "research/decimal_lane/context_rank/cr_jt_reference.hpp",
            "research/decimal_lane/context_rank/cr_jt_types.hpp",
            "research/private_app_cpu/owned_clean_phrase/owned_phrase_primitives.hpp",
            "research/private_app_cpu/owned_clean_phrase/owned_v2_sha256.hpp",
            "research/private_app_cpu/owned_clean_phrase/owned_wire_primitives.hpp",
        ])
        readme = "research/common_cpu_block/README.md"
        for path in material:
            self.assertIn([path,"100644","MATERIAL"],doc["rows"])
        self.assertIn([readme,"100644","OTHER_SELECTED"],doc["rows"])
        for key in ("material", "conventional", "cmake"):
            static[key] = [row for row in static[key] if row[0] not in material]
        del static["configuration"]["clean_common_cpu_block_additions"]
        static["schema"] = "flitz-fs-clang-l0-material-enrollment-v41"
        doc["rows"] = [row for row in doc["rows"] if row[0] not in material | {readme}]
        doc["transition"] = {
            "before_shape_sha256": "2a8f494d53321bec7a6d9a9bcd10ad056dd6aa2400acb117f682d866c6dada8a",
            "current_shape_sha256": "bf98ca465469c39bd5433aad5ace32b826fef0acfc54a80d289ac01ddffd15c5",
            "added": ["clean_product/directory_roster_model.hpp","clean_product/directory_roster_model_tests.cpp","clean_product/p1_fixed18_owner_model.hpp","clean_product/p1_fixed18_owner_model_tests.cpp"],
            "removed": [], "mode_changes": [],
        }
        return doc, static


    def historical_advisory_heavy_shadow(self):
        doc, static = self.historical_p1_runtime_models()
        material = {path for path, _ in M.CLEAN_PRODUCT_P1_RUNTIME_MODELS_ADDITIONS}
        self.assertEqual(material, {
            "clean_product/directory_roster_model.hpp",
            "clean_product/directory_roster_model_tests.cpp",
            "clean_product/p1_fixed18_owner_model.hpp",
            "clean_product/p1_fixed18_owner_model_tests.cpp",
        })
        for path in material:
            self.assertIn([path,"100644","MATERIAL"],doc["rows"])
        for key in ("material", "conventional"):
            static[key] = [row for row in static[key] if row[0] not in material]
        del static["configuration"]["clean_product_p1_runtime_models_additions"]
        static["schema"] = "flitz-fs-clang-l0-material-enrollment-v40"
        doc["rows"] = [row for row in doc["rows"] if row[0] not in material]
        doc["transition"] = {
            "before_shape_sha256": "049b96dfaac9bbe9e9baa823951f4b43a1fcc0eeb2ac6f9bc442435042763fb4",
            "current_shape_sha256": "2a8f494d53321bec7a6d9a9bcd10ad056dd6aa2400acb117f682d866c6dada8a",
            "added": ["tools/ci/flitz_fs_heavy_trigger_shadow.py","tools/ci/flitz_fs_heavy_trigger_shadow_probe.py","tools/ci/test_flitz_fs_heavy_trigger_shadow.py","tools/ci/test_flitz_fs_heavy_trigger_shadow_probe.py"],
            "removed": [], "mode_changes": [],
        }
        return doc, static


    def historical_dormant_clean_win32_link_only(self):
        doc, static = self.historical_advisory_heavy_shadow()
        paths = ['tools/ci/flitz_fs_heavy_trigger_shadow.py', 'tools/ci/flitz_fs_heavy_trigger_shadow_probe.py', 'tools/ci/test_flitz_fs_heavy_trigger_shadow.py', 'tools/ci/test_flitz_fs_heavy_trigger_shadow_probe.py']
        for path in paths:
            self.assertIn([path,"100644","OTHER_SELECTED"],doc["rows"])
        doc["rows"] = [row for row in doc["rows"] if row[0] not in paths]
        doc["transition"] = {'before_shape_sha256': 'a9c1e54600252d0b6c06fd0a2400d3d969ef96b91f5d7aa7f602844c6973121e', 'current_shape_sha256': '049b96dfaac9bbe9e9baa823951f4b43a1fcc0eeb2ac6f9bc442435042763fb4', 'added': ['.github/workflows/flitz-clean-win32-link-only.yml', 'tools/ci/flitz_clean_win32_link_only.ps1'], 'removed': [], 'mode_changes': []}
        return doc, static


    def historical_dormant_md_link_stock(self):
        doc, static = self.historical_dormant_clean_win32_link_only()
        paths = ['.github/workflows/flitz-clean-win32-link-only.yml', 'tools/ci/flitz_clean_win32_link_only.ps1']
        for path in paths:
            self.assertIn([path,"100644","OTHER_SELECTED"],doc["rows"])
        doc["rows"] = [row for row in doc["rows"] if row[0] not in paths]
        doc["transition"] = {
            "before_shape_sha256": "02ec1d56789cecf7a58356697f46deef363588ddbab68fcdb4f21f8228d870bf",
            "current_shape_sha256": "a9c1e54600252d0b6c06fd0a2400d3d969ef96b91f5d7aa7f602844c6973121e",
            "added": [".github/workflows/flitz-clean-win32-link-stock-metadata.yml"],
            "removed": [], "mode_changes": [],
        }
        return doc, static


    def historical_common_completed_producer(self):
        doc, static = self.historical_dormant_md_link_stock()
        path = ".github/workflows/flitz-clean-win32-link-stock-metadata.yml"
        self.assertIn([path,"100644","OTHER_SELECTED"],doc["rows"])
        doc["rows"] = [row for row in doc["rows"] if row[0] != path]
        doc["transition"] = {
            "before_shape_sha256": "cd28d35e9def41cb3de5e50223dc514a0715306a3e451bc03718e12114102b13",
            "current_shape_sha256": "02ec1d56789cecf7a58356697f46deef363588ddbab68fcdb4f21f8228d870bf",
            "added": [
                "tools/ci/flitz_completed_producer_projection.py",
                "tools/ci/test_flitz_completed_producer_projection.py",
            ],
            "removed": [], "mode_changes": [],
        }
        return doc, static


    def historical_native_cancel_fixture(self):
        doc, static = self.historical_common_completed_producer()
        paths = {
            "tools/ci/flitz_completed_producer_projection.py",
            "tools/ci/test_flitz_completed_producer_projection.py",
        }
        for path in paths:
            self.assertIn([path,"100644","OTHER_SELECTED"],doc["rows"])
        doc["rows"] = [row for row in doc["rows"] if row[0] not in paths]
        doc["transition"] = {
            "before_shape_sha256": "d52f47d07d0d973da94695f6b8244292c4385c22e22ee362323f5c7204094b77",
            "current_shape_sha256": "cd28d35e9def41cb3de5e50223dc514a0715306a3e451bc03718e12114102b13",
            "added": [
                "src/clean_native_cancel_fixture_protocol.hpp",
                "src/clean_native_cancel_fixture_win32.hpp",
                "tests/test_clean_native_cancel_fixture_protocol.cpp",
                "tests/test_clean_native_cancel_fixture_win32.cpp",
            ],
            "removed": [], "mode_changes": [],
        }
        return doc, static


    def historical_dormant_clean_product_windows_compile_only(self):
        doc, static = self.historical_native_cancel_fixture()
        material = {path for path, _ in M.CLEAN_NATIVE_CANCEL_FIXTURE_ADDITIONS}
        self.assertEqual(material, {
            "src/clean_native_cancel_fixture_protocol.hpp",
            "src/clean_native_cancel_fixture_win32.hpp",
            "tests/test_clean_native_cancel_fixture_protocol.cpp",
            "tests/test_clean_native_cancel_fixture_win32.cpp",
        })
        for path in material:
            self.assertIn([path,"100644","MATERIAL"],doc["rows"])
        for key in ("material", "conventional"):
            static[key] = [row for row in static[key] if row[0] not in material]
        del static["configuration"]["clean_native_cancel_fixture_additions"]
        static["schema"] = "flitz-fs-clang-l0-material-enrollment-v39"
        doc["rows"] = [row for row in doc["rows"] if row[0] not in material]
        doc["transition"] = {
            "before_shape_sha256": "aa3bb77885c012fb5f7081ee52c88cccd9ee6182b6d32cfa4a341bec744d59f5",
            "current_shape_sha256": "d52f47d07d0d973da94695f6b8244292c4385c22e22ee362323f5c7204094b77",
            "added": [".github/workflows/flitz-clean-win32-compile-only.yml"],
            "removed": [], "mode_changes": [],
        }
        return doc, static


    def historical_clean_product_windows_cli(self):
        doc, static = self.historical_dormant_clean_product_windows_compile_only()
        path = ".github/workflows/flitz-clean-win32-compile-only.yml"
        self.assertIn([path,"100644","OTHER_SELECTED"],doc["rows"])
        doc["rows"] = [row for row in doc["rows"] if row[0] != path]
        doc["transition"] = {
            "before_shape_sha256": "01bc0f84edb444590f59c719f93cfb634e6e3db309793f1f16c1e2eae983dfb8",
            "current_shape_sha256": "aa3bb77885c012fb5f7081ee52c88cccd9ee6182b6d32cfa4a341bec744d59f5",
            "added": ["clean_product/windows_file_cli.cpp"],
            "removed": [], "mode_changes": [],
        }
        return doc, static


    def historical_native_caller_token_metadata(self):
        doc, static = self.historical_clean_product_windows_cli()
        material = {"clean_product/windows_file_cli.cpp"}
        self.assertEqual(material, {path for path, _ in M.CLEAN_PRODUCT_WINDOWS_CLI_ADDITIONS})
        for path in material:
            self.assertIn([path,"100644","MATERIAL"],doc["rows"])
        for key in ("material", "conventional"):
            static[key] = [row for row in static[key] if row[0] not in material]
        del static["configuration"]["clean_product_windows_cli_additions"]
        static["schema"] = "flitz-fs-clang-l0-material-enrollment-v38"
        doc["rows"] = [row for row in doc["rows"] if row[0] not in material]
        doc["transition"] = {
            "before_shape_sha256": "f0acf6cb1aa716ca76f66b8a4897bd30534426ddcebd8e2955943b0ddf3e822a",
            "current_shape_sha256": "01bc0f84edb444590f59c719f93cfb634e6e3db309793f1f16c1e2eae983dfb8",
            "added": [".github/workflows/p0-cfapi-caller-token-metadata.yml","tests/test_cfapi_caller_token_metadata.cpp","tools/ci/flitz_cfapi_caller_token_bootstrap.ps1","tools/ci/flitz_cfapi_caller_token_driver.ps1","tools/ci/flitz_cfapi_caller_token_host.ps1","tools/ci/flitz_cfapi_caller_token_receipt.ps1","tools/ci/flitz_cfapi_caller_token_vault.ps1"],
            "removed": [], "mode_changes": [],
        }
        return doc, static


    def historical_store_provider_driver_documentation(self):
        doc, static = self.historical_native_caller_token_metadata()
        material = {"tests/test_cfapi_caller_token_metadata.cpp"}
        other = {".github/workflows/p0-cfapi-caller-token-metadata.yml",
                 "tools/ci/flitz_cfapi_caller_token_bootstrap.ps1",
                 "tools/ci/flitz_cfapi_caller_token_driver.ps1",
                 "tools/ci/flitz_cfapi_caller_token_host.ps1",
                 "tools/ci/flitz_cfapi_caller_token_receipt.ps1",
                 "tools/ci/flitz_cfapi_caller_token_vault.ps1"}
        paths = material | other
        self.assertEqual(material, {path for path, _ in M.CLEAN_NATIVE_CALLER_TOKEN_METADATA_ADDITIONS})
        for path in material:
            self.assertIn([path,"100644","MATERIAL"],doc["rows"])
        for path in other:
            self.assertIn([path,"100644","OTHER_SELECTED"],doc["rows"])
        for key in ("material", "conventional"):
            static[key] = [row for row in static[key] if row[0] not in material]
        del static["configuration"]["clean_native_caller_token_metadata_additions"]
        static["schema"] = "flitz-fs-clang-l0-material-enrollment-v37"
        doc["rows"] = [row for row in doc["rows"] if row[0] not in paths]
        doc["transition"] = {
            "before_shape_sha256": "7fba2d97be84245bdf52b2a13c942b34fe452309cf54fdcba5eb251c1a6aee85",
            "current_shape_sha256": "f0acf6cb1aa716ca76f66b8a4897bd30534426ddcebd8e2955943b0ddf3e822a",
            "added": ["docs/STORE_ZERO_FEE_DRIVER_EVIDENCE.md",
                      "include/flitz/commerce/store_provider_owner_model.hpp",
                      "tests/store_provider_owner_model_tests.cpp"],
            "removed": [], "mode_changes": [],
        }
        return doc, static


    def historical_native_snapshot_combined(self):
        doc, static = self.historical_store_provider_driver_documentation()
        material = {"include/flitz/commerce/store_provider_owner_model.hpp",
                    "tests/store_provider_owner_model_tests.cpp"}
        documentation = {"docs/STORE_ZERO_FEE_DRIVER_EVIDENCE.md"}
        paths = material | documentation
        self.assertEqual(material, {path for path, _ in M.CLEAN_STORE_PROVIDER_OWNER_ADDITIONS})
        for path in material:
            self.assertIn([path,"100644","MATERIAL"],doc["rows"])
        for path in documentation:
            self.assertIn([path,"100644","DOC_ONLY"],doc["rows"])
        for key in ("material", "conventional"):
            static[key] = [row for row in static[key] if row[0] not in material]
        del static["configuration"]["clean_store_provider_owner_additions"]
        static["schema"] = "flitz-fs-clang-l0-material-enrollment-v36"
        doc["rows"] = [row for row in doc["rows"] if row[0] not in paths]
        doc["transition"] = {
            "before_shape_sha256": "115b0d3524b4df37309de70ee4f907b78b5e4de970311af8d2e7260b1ad97612",
            "current_shape_sha256": "7fba2d97be84245bdf52b2a13c942b34fe452309cf54fdcba5eb251c1a6aee85",
            "added": [".github/workflows/p0-cfapi-snapshot-combined-native.yml",
                      "tests/test_clean_native_committed_snapshot.cpp",
                      "tests/test_clean_native_snapshot_journal_producer.cpp",
                      "tools/ci/flitz_cfapi_native_snapshot_combined_bootstrap.ps1",
                      "tools/ci/flitz_cfapi_native_snapshot_combined_driver.ps1",
                      "tools/ci/flitz_cfapi_native_snapshot_combined_host.ps1",
                      "tools/ci/flitz_cfapi_native_snapshot_combined_vault.ps1"],
            "removed": [], "mode_changes": [],
        }
        return doc, static


    def historical_native_cancel_model(self):
        doc, static = self.historical_native_snapshot_combined()
        material = {"tests/test_clean_native_committed_snapshot.cpp",
                 "tests/test_clean_native_snapshot_journal_producer.cpp"}
        other = {".github/workflows/p0-cfapi-snapshot-combined-native.yml",
                 "tools/ci/flitz_cfapi_native_snapshot_combined_bootstrap.ps1",
                 "tools/ci/flitz_cfapi_native_snapshot_combined_driver.ps1",
                 "tools/ci/flitz_cfapi_native_snapshot_combined_host.ps1",
                 "tools/ci/flitz_cfapi_native_snapshot_combined_vault.ps1"}
        paths = material | other
        self.assertEqual(material, {path for path, _ in M.CLEAN_NATIVE_SNAPSHOT_COMBINED_ADDITIONS})
        for path in material:
            self.assertIn([path,"100644","MATERIAL"],doc["rows"])
        for path in other:
            self.assertIn([path,"100644","OTHER_SELECTED"],doc["rows"])
        for key in ("material", "conventional"):
            static[key] = [row for row in static[key] if row[0] not in material]
        del static["configuration"]["clean_native_snapshot_combined_additions"]
        static["schema"] = "flitz-fs-clang-l0-material-enrollment-v35"
        doc["rows"] = [row for row in doc["rows"] if row[0] not in paths]
        doc["transition"] = {
            "before_shape_sha256": "8f5ab07db7f0c83770e7acce31f75e3ca46a49f605dd67a4b511b2c4f1ba280f",
            "current_shape_sha256": "115b0d3524b4df37309de70ee4f907b78b5e4de970311af8d2e7260b1ad97612",
            "added": ["src/clean_native_cancel_model.hpp",
                      "tests/test_clean_native_cancel_model.cpp"],
            "removed": [], "mode_changes": [],
        }
        return doc, static


    def historical_native_snapshot_regression(self):
        doc, static = self.historical_native_cancel_model()
        paths = {"src/clean_native_cancel_model.hpp",
                 "tests/test_clean_native_cancel_model.cpp"}
        self.assertEqual(paths, {path for path, _ in M.CLEAN_NATIVE_CANCEL_MODEL_ADDITIONS})
        for path in paths:
            self.assertIn([path,"100644","MATERIAL"],doc["rows"])
        for key in ("material", "conventional"):
            static[key] = [row for row in static[key] if row[0] not in paths]
        del static["configuration"]["clean_native_cancel_model_additions"]
        static["schema"] = "flitz-fs-clang-l0-material-enrollment-v34"
        doc["rows"] = [row for row in doc["rows"] if row[0] not in paths]
        doc["transition"] = {
            "before_shape_sha256": "df60a283268b796c2382ef7a45124675f27ae437d0a63eba2180fccb42cb651c",
            "current_shape_sha256": "8f5ab07db7f0c83770e7acce31f75e3ca46a49f605dd67a4b511b2c4f1ba280f",
            "added": ["src/clean_native_committed_snapshot.hpp",
                      "src/clean_snapshot_journal_token.hpp"],
            "removed": [], "mode_changes": [],
        }
        return doc, static


    def historical_snapshot_relay(self):
        doc, static = self.historical_native_snapshot_regression()
        paths = {"src/clean_native_committed_snapshot.hpp",
                 "src/clean_snapshot_journal_token.hpp"}
        self.assertEqual(paths, {path for path, _ in M.CLEAN_NATIVE_SNAPSHOT_REGRESSION_ADDITIONS})
        for path in paths:
            self.assertIn([path,"100644","MATERIAL"],doc["rows"])
        for key in ("material", "conventional"):
            static[key] = [row for row in static[key] if row[0] not in paths]
        del static["configuration"]["clean_native_snapshot_regression_additions"]
        static["schema"] = "flitz-fs-clang-l0-material-enrollment-v33"
        doc["rows"] = [row for row in doc["rows"] if row[0] not in paths]
        doc["transition"] = {
            "before_shape_sha256": "2abd2074773cc46fba0c0eeffc43ee42b307254346a5eeb4ee65787dbdaa4ca3",
            "current_shape_sha256": "df60a283268b796c2382ef7a45124675f27ae437d0a63eba2180fccb42cb651c",
            "added": [".github/workflows/p0-cfapi-snapshot-relay-pure.yml",
                      "tools/ci/flitz_cfapi_native_snapshot_receipt.ps1"],
            "removed": [], "mode_changes": [],
        }
        return doc, static


    def historical_shared_commerce(self):
        doc, static = self.historical_snapshot_relay()
        paths = {".github/workflows/p0-cfapi-snapshot-relay-pure.yml",
                 "tools/ci/flitz_cfapi_native_snapshot_receipt.ps1"}
        for path in paths:
            self.assertIn([path,"100644","OTHER_SELECTED"],doc["rows"])
        doc["rows"] = [row for row in doc["rows"] if row[0] not in paths]
        doc["transition"] = {
            "before_shape_sha256": "5e8d36f34dd4d00abfe98113495991c2695d78436d0f0a672f26f132adaac5ac",
            "current_shape_sha256": "2abd2074773cc46fba0c0eeffc43ee42b307254346a5eeb4ee65787dbdaa4ca3",
            "added": ["docs/STORE_ENTITLEMENT_READINESS.md"],
            "removed": [], "mode_changes": [],
        }
        return doc, static


    def historical_committed_snapshot(self):
        doc, static = self.historical_shared_commerce()
        path = "docs/STORE_ENTITLEMENT_READINESS.md"
        self.assertIn([path,"100644","DOC_ONLY"],doc["rows"])
        doc["rows"] = [row for row in doc["rows"] if row[0] != path]
        doc["transition"] = {
            "before_shape_sha256": "676748a220e090edee47ca8c9ea191df788c6aa99f4a674fc4132c65325cd3c8",
            "current_shape_sha256": "5e8d36f34dd4d00abfe98113495991c2695d78436d0f0a672f26f132adaac5ac",
            "added": ["src/clean_committed_readonly_snapshot.hpp","tests/test_clean_committed_readonly_snapshot.cpp"],
            "removed": [], "mode_changes": [],
        }
        return doc, static


    def historical_bounded_research(self):
        doc, static = self.historical_committed_snapshot()
        paths = {"src/clean_committed_readonly_snapshot.hpp", "tests/test_clean_committed_readonly_snapshot.cpp"}
        self.assertEqual(paths, {path for path, _ in M.CLEAN_COMMITTED_READONLY_SNAPSHOT_ADDITIONS})
        for key in ("material", "conventional"):
            static[key] = [row for row in static[key] if row[0] not in paths]
        del static["configuration"]["clean_committed_readonly_snapshot_additions"]
        static["schema"] = "flitz-fs-clang-l0-material-enrollment-v32"
        doc["rows"] = [row for row in doc["rows"] if row[0] not in paths]
        doc["transition"] = {
            "before_shape_sha256": "5b26fcade75ea92a9e5af75ead6779822b958653df33f5a866b1a652f182137d",
            "current_shape_sha256": "676748a220e090edee47ca8c9ea191df788c6aa99f4a674fc4132c65325cd3c8",
            "added": ["src/clean_pair_residual_research.hpp","src/clean_shift_edit_envelope.hpp","src/clean_shift_edit_research.hpp","tests/clean_shift_edit_research_oracle.hpp","tests/test_clean_pair_residual_research.cpp","tests/test_clean_shift_edit_envelope.cpp","tests/test_clean_shift_edit_research.cpp","tools/ci/flitz_clean_product_cmake_observation.py","tools/ci/test_flitz_clean_product_cmake_observation.py"],
            "removed": [], "mode_changes": [],
        }
        return doc, static


    def historical_common_mandatory(self):
        doc, static = self.historical_bounded_research()
        research = {"src/clean_pair_residual_research.hpp", "src/clean_shift_edit_envelope.hpp", "src/clean_shift_edit_research.hpp", "tests/clean_shift_edit_research_oracle.hpp", "tests/test_clean_pair_residual_research.cpp", "tests/test_clean_shift_edit_envelope.cpp", "tests/test_clean_shift_edit_research.cpp"}
        extras = {"tools/ci/flitz_clean_product_cmake_observation.py", "tools/ci/test_flitz_clean_product_cmake_observation.py"}
        self.assertEqual(research, {path for path, _ in M.CLEAN_BOUNDED_COMPRESSION_RESEARCH_ADDITIONS})
        for key in ("material", "conventional"):
            static[key] = [row for row in static[key] if row[0] not in research]
        del static["configuration"]["clean_bounded_compression_research_additions"]
        static["schema"] = "flitz-fs-clang-l0-material-enrollment-v31"
        doc["rows"] = [row for row in doc["rows"] if row[0] not in research|extras]
        doc["transition"] = {
            "before_shape_sha256": "d850ca29aca40ba95414d7c2d469d1a4cd12bfaafc6639bf07c986aa14792fea",
            "current_shape_sha256": "5b26fcade75ea92a9e5af75ead6779822b958653df33f5a866b1a652f182137d",
            "added": [".github/workflows/flitz-mandatory-development-tools.yml","tools/ci/flitz_mandatory_development_tool_route.py","tools/ci/flitz_mandatory_development_tools.json","tools/ci/test_flitz_mandatory_development_tool_route.py"],
            "removed": [], "mode_changes": [],
        }
        return doc, static


    def historical_common_gitleaks(self):
        doc, static = self.historical_common_mandatory()
        paths = {".github/workflows/flitz-mandatory-development-tools.yml", "tools/ci/flitz_mandatory_development_tool_route.py", "tools/ci/flitz_mandatory_development_tools.json", "tools/ci/test_flitz_mandatory_development_tool_route.py"}
        doc["rows"] = [row for row in doc["rows"] if row[0] not in paths]
        doc["transition"] = {
            "before_shape_sha256": "b1b9cc67bd981948c0bc7efd1467f6d1cb9f783de44e73fdb820baa408722736",
            "current_shape_sha256": "d850ca29aca40ba95414d7c2d469d1a4cd12bfaafc6639bf07c986aa14792fea",
            "added": [".github/gitleaks.toml","tools/ci/flitz_gitleaks_boundary.py","tools/ci/test_flitz_gitleaks_boundary.py"],
            "removed": [], "mode_changes": [],
        }
        return doc, static


    def historical_clean_product_seed(self):
        doc, static = self.historical_common_gitleaks()
        paths = {".github/gitleaks.toml", "tools/ci/flitz_gitleaks_boundary.py", "tools/ci/test_flitz_gitleaks_boundary.py"}
        doc["rows"] = [row for row in doc["rows"] if row[0] not in paths]
        doc["transition"] = {
            "before_shape_sha256": "b30d1ee7a6d80f8bc88b7fdb5b8548893a74b5e1f5ec69ecb58980a3edaa70b4",
            "current_shape_sha256": "b1b9cc67bd981948c0bc7efd1467f6d1cb9f783de44e73fdb820baa408722736",
            "added": ["clean_product/CMakeLists.txt","src/clean_file_core.cpp","src/clean_file_core.hpp","src/clean_file_dev_linux.cpp","tests/test_clean_file_core.cpp"],
            "removed": [], "mode_changes": [],
        }
        return doc, static


    def historical_mandatory_style_workflow(self):
        doc, static = self.historical_clean_product_seed()
        paths = {path for path, _ in M.CLEAN_PRODUCT_SEED_ADDITIONS}
        self.assertEqual(paths, {"clean_product/CMakeLists.txt", "src/clean_file_core.cpp",
                                 "src/clean_file_core.hpp", "src/clean_file_dev_linux.cpp",
                                 "tests/test_clean_file_core.cpp"})
        for key in ("material", "conventional", "cmake"):
            static[key] = [row for row in static[key] if row[0] not in paths]
        del static["configuration"]["clean_product_seed_additions"]
        static["schema"] = "flitz-fs-clang-l0-material-enrollment-v30"
        doc["rows"] = [row for row in doc["rows"] if row[0] not in paths]
        doc["transition"] = {
            "before_shape_sha256": "35c01f2d4de5909a0547ab1458b08e2341107ccb34855f611cf76c4976f36e0b",
            "current_shape_sha256": "b30d1ee7a6d80f8bc88b7fdb5b8548893a74b5e1f5ec69ecb58980a3edaa70b4",
            "added": [".github/workflows/flitz-mandatory-development-tool-style-qualification.yml"],
            "removed": [], "mode_changes": [],
        }
        return doc, static


    def historical_native_emit_workflow(self):
        doc, static = self.historical_mandatory_style_workflow()
        path = ".github/workflows/flitz-mandatory-development-tool-style-qualification.yml"
        doc["rows"] = [row for row in doc["rows"] if row[0] != path]
        doc["transition"] = {
            "before_shape_sha256": "61258224d1494ad924a8e1e06f684ec2a4df0522a8c7794d053c09d1bc7df813",
            "current_shape_sha256": "35c01f2d4de5909a0547ab1458b08e2341107ccb34855f611cf76c4976f36e0b",
            "added": [".github/workflows/p0-cfapi-native-emit.yml", "tools/ci/flitz_cfapi_native_emit_bootstrap.ps1"],
            "removed": [], "mode_changes": [],
        }
        return doc, static

    def historical_v30(self):
        doc, static = self.historical_native_emit_workflow()
        paths = {".github/workflows/p0-cfapi-native-emit.yml", "tools/ci/flitz_cfapi_native_emit_bootstrap.ps1"}
        doc["rows"] = [row for row in doc["rows"] if row[0] not in paths]
        doc["transition"] = {
            "before_shape_sha256": "2a63fc96057c47fa6d5e0fea57d0852fd9c1210809d988015cbb484e87bacbed",
            "current_shape_sha256": "61258224d1494ad924a8e1e06f684ec2a4df0522a8c7794d053c09d1bc7df813",
            "added": ["src/clean_dirty_writeback_journal.hpp", "tests/test_clean_dirty_writeback_journal.cpp"],
            "removed": [], "mode_changes": [],
        }
        return doc, static

    def historical_v29(self):
        doc, static = self.historical_v30()
        paths = {path for path, _ in M.CLEAN_DIRTY_WRITEBACK_JOURNAL_ADDITIONS}
        self.assertEqual(paths, {"src/clean_dirty_writeback_journal.hpp", "tests/test_clean_dirty_writeback_journal.cpp"})
        for key in ("material", "conventional"):
            static[key] = [row for row in static[key] if row[0] not in paths]
        del static["configuration"]["clean_dirty_writeback_journal_additions"]
        static["schema"] = "flitz-fs-clang-l0-material-enrollment-v29"
        doc["rows"] = [row for row in doc["rows"] if row[0] not in paths]
        doc["transition"] = {
            "before_shape_sha256": "fabf17470450ce4d0d66bcb37f2468f37fcbcdf33e8637d8f2f4288a307e7944",
            "current_shape_sha256": "2a63fc96057c47fa6d5e0fea57d0852fd9c1210809d988015cbb484e87bacbed",
            "added": ["src/clean_local_capacity.hpp","src/clean_native_persistent_vault.cpp",
                      "src/clean_native_persistent_vault.hpp","tests/test_cfapi_standalone_writeback_metadata.cpp",
                      "tests/test_clean_local_capacity.cpp","tests/test_clean_native_persistent_vault.cpp",
                      "tools/ci/flitz_cfapi_native_persistent_receipt.ps1"],
            "removed": [], "mode_changes": [],
        }
        return doc, static

    def historical_persistent_native_workflow(self):
        doc, static = self.historical_v29()
        material = {path for path, _ in (*M.CLEAN_LOCAL_CAPACITY_ADDITIONS,
                    *M.CLEAN_NATIVE_PERSISTENT_VAULT_ADDITIONS, *M.CLEAN_NATIVE_WRITEBACK_METADATA_ADDITIONS)}
        other = {"tools/ci/flitz_cfapi_native_persistent_receipt.ps1"}
        self.assertEqual((len(material), len(other)), (6, 1))
        for key in ("material", "conventional"):
            static[key] = [row for row in static[key] if row[0] not in material]
        for key in ("clean_local_capacity_additions", "clean_native_persistent_vault_additions",
                    "clean_native_writeback_metadata_additions"):
            del static["configuration"][key]
        static["schema"] = "flitz-fs-clang-l0-material-enrollment-v28"
        doc["rows"] = [row for row in doc["rows"] if row[0] not in material | other]
        doc["transition"] = {
            "before_shape_sha256": "dbbd4ccc8f668e5844ebaa6c498d1d430f6584f3a6e962ac18c4004da1fca689",
            "current_shape_sha256": "fabf17470450ce4d0d66bcb37f2468f37fcbcdf33e8637d8f2f4288a307e7944",
            "added": [".github/workflows/p0-cfapi-persistent-native-vault.yml",
                      "tools/ci/flitz_cfapi_native_persistent_bootstrap.ps1"],
            "removed": [], "mode_changes": [],
        }
        return doc, static

    def historical_automatic_sarif_gate(self):
        doc, static = self.historical_persistent_native_workflow()
        paths = set([".github/workflows/p0-cfapi-persistent-native-vault.yml","tools/ci/flitz_cfapi_native_persistent_bootstrap.ps1"])
        self.assertEqual(len(paths), 2)
        doc["rows"] = [row for row in doc["rows"] if row[0] not in paths]
        doc["transition"] = {
            "before_shape_sha256": "e944ebde31198e5e486510004579b8b0290965f2fd16d199fa8b71bf423be77d",
            "current_shape_sha256": "dbbd4ccc8f668e5844ebaa6c498d1d430f6584f3a6e962ac18c4004da1fca689",
            "added": list(R.AUTOMATIC_SARIF_GATE_INPUTS),
            "removed": [], "mode_changes": [],
        }
        return doc, static

    def historical_native_bridge_v28(self):
        doc, static = self.historical_automatic_sarif_gate()
        auto = set(R.AUTOMATIC_SARIF_GATE_INPUTS)
        self.assertEqual(len(auto), 5)
        doc["rows"] = [row for row in doc["rows"] if row[0] not in auto]
        doc["transition"] = {
            "before_shape_sha256": "d32fc9e127c9860b3d441f24de7747966505fed0262dfba6628683870ac8a550",
            "current_shape_sha256": "e944ebde31198e5e486510004579b8b0290965f2fd16d199fa8b71bf423be77d",
            "added": [".github/workflows/flitz-clean-native-continuations.yml","src/clean_cfapi_emit_claim_bridge.hpp","src/clean_native_cold_process.cpp","src/clean_native_cold_process.hpp","src/clean_ordinary_ingest.cpp","src/clean_ordinary_ingest.hpp","tests/test_cfapi_clean_ordinary_ingest.cpp","tests/test_clean_cfapi_emit_claim_bridge.cpp","tests/test_clean_native_cold_process.cpp","tools/ci/flitz_cfapi_native_cold_ingest.ps1","tools/ci/flitz_cfapi_native_ordinary_bootstrap.ps1"],
            "removed": [], "mode_changes": [],
        }
        return doc, static

    def historical_persistent_v27(self):
        doc, static = self.historical_native_bridge_v28()
        material = {path for path, _ in (*M.CLEAN_NATIVE_COLD_INGEST_ADDITIONS, *M.CLEAN_CFAPI_EMIT_CLAIM_BRIDGE_ADDITIONS)}
        other = {".github/workflows/flitz-clean-native-continuations.yml", "tools/ci/flitz_cfapi_native_cold_ingest.ps1", "tools/ci/flitz_cfapi_native_ordinary_bootstrap.ps1"}
        self.assertEqual(len(material), 8)
        self.assertEqual(len(other), 3)
        for key in ("material", "conventional"):
            static[key] = [row for row in static[key] if row[0] not in material]
        del static["configuration"]["clean_native_cold_ingest_additions"]
        del static["configuration"]["clean_cfapi_emit_claim_bridge_additions"]
        static["schema"] = "flitz-fs-clang-l0-material-enrollment-v27"
        doc["rows"] = [row for row in doc["rows"] if row[0] not in material | other]
        doc["transition"] = {
            "before_shape_sha256": "87e49675bd9eb880206977424f2d8b09f9e931403572f11b6a82d2f978532544",
            "current_shape_sha256": "d32fc9e127c9860b3d441f24de7747966505fed0262dfba6628683870ac8a550",
            "added": sorted(path for path, _ in M.CLEAN_PERSISTENT_VAULT_AUTHORITY_ADDITIONS),
            "removed": [], "mode_changes": [],
        }
        return doc, static

    def historical_emit_v26(self):
        doc, static = self.historical_persistent_v27()
        paths = {path for path, _ in M.CLEAN_PERSISTENT_VAULT_AUTHORITY_ADDITIONS}
        self.assertEqual(paths, {"src/clean_persistent_vault_authority.hpp", "tests/test_clean_persistent_vault_authority.cpp"})
        for key in ("material", "conventional"):
            static[key] = [row for row in static[key] if row[0] not in paths]
        del static["configuration"]["clean_persistent_vault_authority_additions"]
        static["schema"] = "flitz-fs-clang-l0-material-enrollment-v26"
        doc["rows"] = [row for row in doc["rows"] if row[0] not in paths]
        doc["transition"] = {
            "before_shape_sha256": "2cec424bc57bfa3771cee3d660ee0e0f7b52292df8c29a0a580037baffbf7bcb",
            "current_shape_sha256": "87e49675bd9eb880206977424f2d8b09f9e931403572f11b6a82d2f978532544",
            "added": ["src/clean_cfapi_emit.hpp", "tests/test_clean_cfapi_emit.cpp"],
            "removed": [], "mode_changes": [],
        }
        return doc, static

    def historical_common_retail_v25(self):
        doc, static = self.historical_emit_v26()
        paths = {path for path, _ in M.CLEAN_CFAPI_EMIT_ADDITIONS}
        self.assertEqual(paths, {"src/clean_cfapi_emit.hpp", "tests/test_clean_cfapi_emit.cpp"})
        for key in ("material", "conventional"):
            static[key] = [row for row in static[key] if row[0] not in paths]
        del static["configuration"]["clean_cfapi_emit_additions"]
        static["schema"] = "flitz-fs-clang-l0-material-enrollment-v25"
        doc["rows"] = [row for row in doc["rows"] if row[0] not in paths]
        doc["transition"] = {
            "before_shape_sha256": "b07e93f440d0331f851d1e17a955e1ec68519a79a6e449c3fc14be4361e79cdc",
            "current_shape_sha256": "2cec424bc57bfa3771cee3d660ee0e0f7b52292df8c29a0a580037baffbf7bcb",
            "added": [
                "tools/ci/flitz_retail_artifact_evidence.py",
                "tools/ci/flitz_retail_source_map.py",
                "tools/ci/test_flitz_retail_artifact_evidence.py",
                "tools/ci/test_flitz_retail_source_map.py",
            ],
            "removed": [], "mode_changes": [],
        }
        return doc, static

    def historical_store_v25(self):
        doc, static = self.historical_common_retail_v25()
        paths = {
            "tools/ci/flitz_retail_artifact_evidence.py",
            "tools/ci/flitz_retail_source_map.py",
            "tools/ci/test_flitz_retail_artifact_evidence.py",
            "tools/ci/test_flitz_retail_source_map.py",
        }
        doc["rows"] = [row for row in doc["rows"] if row[0] not in paths]
        doc["transition"] = {
            "before_shape_sha256": "ca17149781d1fd61199fe62dc24320bef3abe81986296aa977956acb5494817d",
            "current_shape_sha256": "b07e93f440d0331f851d1e17a955e1ec68519a79a6e449c3fc14be4361e79cdc",
            "added": sorted(path for path, _ in M.STORE_FEATURE_POLICY_ADDITIONS) +
                     ["tools/ci/flitz_cfapi_native_host.ps1", "tools/ci/flitz_cfapi_native_vault.ps1"],
            "removed": [], "mode_changes": [],
        }
        self.assertEqual(doc["transition"]["added"], sorted(doc["transition"]["added"]))
        return doc, static

    def historical_native_v24(self):
        doc, static = self.historical_store_v25()
        material = {path for path, _ in M.STORE_FEATURE_POLICY_ADDITIONS}
        helpers = {"tools/ci/flitz_cfapi_native_host.ps1", "tools/ci/flitz_cfapi_native_vault.ps1"}
        self.assertEqual(material, {"include/flitz/commerce/store_feature_policy.hpp",
                                    "tests/store_feature_policy_tests.cpp"})
        for key in ("material", "conventional"):
            static[key] = [row for row in static[key] if row[0] not in material]
        del static["configuration"]["store_feature_policy_additions"]
        static["schema"] = "flitz-fs-clang-l0-material-enrollment-v24"
        doc["rows"] = [row for row in doc["rows"] if row[0] not in material | helpers]
        doc["transition"] = {
            "before_shape_sha256": "f232c4da92d1da5a63412b11d9712be1f1fddb6a79905644cb2d999df2d08de0",
            "current_shape_sha256": "ca17149781d1fd61199fe62dc24320bef3abe81986296aa977956acb5494817d",
            "added": sorted(path for path, _ in (*M.CLEAN_NATIVE_TRANSPORT_ADDITIONS,
                                                *M.CLEAN_NATIVE_VAULT_ADDITIONS,
                                                *M.CLEAN_CFAPI_REQUEST_LEDGER_ADDITIONS)),
            "removed": [], "mode_changes": [],
        }
        return doc, static

    def historical_cold_ticket_v23(self):
        doc, static = self.historical_native_v24()
        paths = {path for path, _ in (*M.CLEAN_NATIVE_TRANSPORT_ADDITIONS,
                                      *M.CLEAN_NATIVE_VAULT_ADDITIONS,
                                      *M.CLEAN_CFAPI_REQUEST_LEDGER_ADDITIONS)}
        self.assertEqual(paths, {"src/cfapi_standalone_transport.cpp",
                                 "src/cfapi_standalone_transport.hpp",
                                 "src/clean_cfapi_request_ledger.hpp",
                                 "src/clean_native_vault_transaction.cpp",
                                 "src/clean_native_vault_transaction.hpp",
                                 "tests/test_cfapi_standalone_held_body.cpp",
                                 "tests/test_cfapi_standalone_read.cpp",
                                 "tests/test_cfapi_standalone_writeback.cpp",
                                 "tests/test_clean_cfapi_request_ledger.cpp",
                                 "tests/test_clean_native_vault_transaction.cpp"})
        for key in ("material", "conventional"):
            static[key] = [row for row in static[key] if row[0] not in paths]
        for key in ("clean_native_transport_additions", "clean_native_vault_additions",
                    "clean_cfapi_request_ledger_additions"):
            del static["configuration"][key]
        static["schema"] = "flitz-fs-clang-l0-material-enrollment-v23"
        doc["rows"] = [row for row in doc["rows"] if row[0] not in paths]
        doc["transition"] = {
            "before_shape_sha256": "9a1aab87a5935c07b80b8baf730790829a8b41350b1c4ae0a893464ba8c856b6",
            "current_shape_sha256": "f232c4da92d1da5a63412b11d9712be1f1fddb6a79905644cb2d999df2d08de0",
            "added": [".github/workflows/p0-cfapi-standalone-native-transport.yml",
                      "src/clean_cold_reopen.hpp",
                      "src/clean_cold_ticket.hpp",
                      "src/clean_logical_digest.hpp",
                      "tests/test_clean_cold_reopen.cpp",
                      "tests/test_clean_cold_ticket.cpp"],
            "removed": [], "mode_changes": [],
        }
        return doc, static

    def historical_combined_v22(self):
        doc, static = self.historical_cold_ticket_v23()
        material_paths = {path for path, _ in (*M.CLEAN_COLD_REOPEN_ADDITIONS, *M.CLEAN_COLD_TICKET_ADDITIONS)}
        self.assertEqual(material_paths, {"src/clean_cold_reopen.hpp", "src/clean_cold_ticket.hpp",
                                         "src/clean_logical_digest.hpp", "tests/test_clean_cold_reopen.cpp",
                                         "tests/test_clean_cold_ticket.cpp"})
        for key in ("material", "conventional"):
            static[key] = [row for row in static[key] if row[0] not in material_paths]
        for key in ("clean_cold_reopen_additions", "clean_cold_ticket_additions"):
            del static["configuration"][key]
        static["schema"] = "flitz-fs-clang-l0-material-enrollment-v22"
        paths = material_paths | {".github/workflows/p0-cfapi-standalone-native-transport.yml"}
        doc["rows"] = [row for row in doc["rows"] if row[0] not in paths]
        doc["transition"] = {
            "before_shape_sha256": "03c88b9c07686aa41815c8d9c3b42cf3b715537ec5a02d80fb2b0ac015c02322",
            "current_shape_sha256": "9a1aab87a5935c07b80b8baf730790829a8b41350b1c4ae0a893464ba8c856b6",
            "added": ["src/clean_cfapi_range_plan.hpp","src/clean_generation_recovery.hpp","tests/test_clean_cfapi_range_plan.cpp","tests/test_clean_generation_recovery.cpp"],
            "removed": [], "mode_changes": [],
        }
        return doc, static

    def historical_history_v1(self):
        doc, static = self.historical_combined_v22()
        paths = {path for path, _ in (*M.CLEAN_RECOVERY_ADDITIONS, *M.CLEAN_CFAPI_RANGE_ADDITIONS)}
        self.assertEqual(paths, {"src/clean_cfapi_range_plan.hpp", "src/clean_generation_recovery.hpp", "tests/test_clean_cfapi_range_plan.cpp", "tests/test_clean_generation_recovery.cpp"})
        for key in ("material", "conventional"):
            static[key] = [row for row in static[key] if row[0] not in paths]
        for key in ("clean_recovery_additions", "clean_cfapi_range_additions"):
            del static["configuration"][key]
        static["schema"] = "flitz-fs-clang-l0-material-enrollment-v21"
        doc["rows"] = [row for row in doc["rows"] if row[0] not in paths]
        doc["transition"] = {
            "before_shape_sha256": "fb80cba1a79a99df840b30b16d80e909250d254e14c7f61f4ac56dc7d577d6ad",
            "current_shape_sha256": "03c88b9c07686aa41815c8d9c3b42cf3b715537ec5a02d80fb2b0ac015c02322",
            "added": [".github/workflows/flitz-private-history-identity-proof.yml"],
            "removed": [], "mode_changes": [],
        }
        return doc, static

    def historical_clean_v21(self):
        doc, static = self.historical_history_v1()
        doc["rows"] = [row for row in doc["rows"] if row[0] != ".github/workflows/flitz-private-history-identity-proof.yml"]
        doc["transition"] = {
            "before_shape_sha256": "b86160348a13c46b4ea029178d3985754f0e927b9f1dc87d6980affb93e594a4",
            "current_shape_sha256": "fb80cba1a79a99df840b30b16d80e909250d254e14c7f61f4ac56dc7d577d6ad",
            "added": sorted(path for path, _ in M.CLEAN_GENERATION_ADDITIONS),
            "removed": [], "mode_changes": [],
        }
        return doc, static

    def historical_mixed(self):
        doc, static = self.historical_clean_v21()
        paths = {path for path, _ in M.CLEAN_GENERATION_ADDITIONS}
        self.assertEqual(paths, {"src/clean_generation.hpp", "src/framed_prefix_block_research.hpp", "tests/clean_generation/CMakeLists.txt", "tests/test_clean_generation.cpp", "tests/test_framed_prefix_block_research.cpp"})
        for key in ("material", "conventional", "cmake"):
            static[key] = [row for row in static[key] if row[0] not in paths]
        del static["configuration"]["clean_generation_additions"]
        static["schema"] = "flitz-fs-clang-l0-material-enrollment-v20"
        doc["rows"] = [row for row in doc["rows"] if row[0] not in paths]
        doc["transition"] = {
            "before_shape_sha256": "41f64d45ac62ee47f734186f468fd01baba9438e003ae03591c1d903b8b473a7",
            "current_shape_sha256": "b86160348a13c46b4ea029178d3985754f0e927b9f1dc87d6980affb93e594a4",
            "added": ["LICENSES/AGPL-3.0.txt"], "removed": [], "mode_changes": [],
        }
        return doc, static

    def historical_c1(self):
        doc, static = self.historical_mixed()
        doc["rows"] = [row for row in doc["rows"] if row[0] != "LICENSES/AGPL-3.0.txt"]
        doc["transition"] = {
            "before_shape_sha256": "2853a775685b7028179d16b01b0d9c0ace5d223277534b5ede52098197261eb1",
            "current_shape_sha256": "41f64d45ac62ee47f734186f468fd01baba9438e003ae03591c1d903b8b473a7",
            "added": ["tools/ci/flitz_source_policy_v2.json"], "removed": [], "mode_changes": [],
        }
        return doc, static

    def historical_p1(self):
        doc, static = self.historical_c1()
        doc["rows"] = [row for row in doc["rows"] if row[0] != "tools/ci/flitz_source_policy_v2.json"]
        doc["transition"] = {"before_shape_sha256": "e6f0867a11710a27216c449971256bd0f2de0d07f12e616de8b522bde16fd2d1","current_shape_sha256": "2853a775685b7028179d16b01b0d9c0ace5d223277534b5ede52098197261eb1","added": ["src/cfapi_projection_source.cpp","src/cfapi_projection_source.hpp","tests/test_cfapi_projection_source.cpp"],"removed": [],"mode_changes": []}
        return doc, static

    def historical_stage_a(self):
        doc, static = self.historical_p1()
        paths = {path for path, _ in M.CFAPI_P1_ADDITIONS}
        self.assertEqual(paths, {"src/cfapi_projection_source.cpp",
                                 "src/cfapi_projection_source.hpp",
                                 "tests/test_cfapi_projection_source.cpp"})
        for key in ("material", "conventional"):
            static[key] = [row for row in static[key] if row[0] not in paths]
        del static["configuration"]["cfapi_p1_additions"]
        static["schema"] = "flitz-fs-clang-l0-material-enrollment-v19"
        doc["rows"] = [row for row in doc["rows"] if row[0] not in paths]
        doc["transition"] = {"before_shape_sha256": "f0d388e6e9fb05866e5bef2b86f1f26ce626331b7d60953131f35abfa3c1b04d","current_shape_sha256": "e6f0867a11710a27216c449971256bd0f2de0d07f12e616de8b522bde16fd2d1","added": ["tools/ci/flitz_nested_source_consistency.py","tools/ci/flitz_source_historical_authority.json","tools/ci/flitz_store_local_msix_profile.py","tools/ci/test_flitz_nested_source_consistency.py","tools/ci/test_flitz_store_local_msix_profile.py"],"removed": [],"mode_changes": []}
        return doc, static

    def historical_cfapi_local_compressed_read(self):
        doc, static = self.historical_stage_a()
        paths = ["tools/ci/flitz_nested_source_consistency.py","tools/ci/flitz_source_historical_authority.json","tools/ci/flitz_store_local_msix_profile.py","tools/ci/test_flitz_nested_source_consistency.py","tools/ci/test_flitz_store_local_msix_profile.py"]
        doc["rows"] = [row for row in doc["rows"] if row[0] not in paths]
        doc["transition"] = {
            "before_shape_sha256": "21d1d4143820439e28a5f1af7ad8bca3bbce76c290e2ff2b378c42c46a16d176",
            "current_shape_sha256": "f0d388e6e9fb05866e5bef2b86f1f26ce626331b7d60953131f35abfa3c1b04d",
            "added": [".github/workflows/p0-cfapi-local-compressed-read.yml"],
            "removed": [], "mode_changes": [],
        }
        return doc, static

    def historical_common_license_provenance(self):
        doc, static = self.historical_cfapi_local_compressed_read()
        doc["rows"] = [row for row in doc["rows"] if row[0] != ".github/workflows/p0-cfapi-local-compressed-read.yml"]
        doc["transition"] = {
            "before_shape_sha256": "812fa49486a8d5e2c40822c46b4bdbd35d188fd28731b91b98b0edd1ffaa69fd",
            "current_shape_sha256": "21d1d4143820439e28a5f1af7ad8bca3bbce76c290e2ff2b378c42c46a16d176",
            "added": ["tools/ci/flitz_license_provenance.py", "tools/ci/test_flitz_license_provenance.py"],
            "removed": [], "mode_changes": [],
        }
        return doc, static

    def historical_b2a_roslyn_loaded_stock(self):
        doc, static = self.historical_common_license_provenance()
        paths = {"tools/ci/flitz_license_provenance.py", "tools/ci/test_flitz_license_provenance.py"}
        doc["rows"] = [row for row in doc["rows"] if row[0] not in paths]
        doc["transition"] = {
            "before_shape_sha256": "3c7b782f012c317091550855e5c62154f0604fef4ad767dfad3b5ba2efdaff72",
            "current_shape_sha256": "812fa49486a8d5e2c40822c46b4bdbd35d188fd28731b91b98b0edd1ffaa69fd",
            "added": [".github/workflows/p0-fixed-carrier-preparation-roslyn-diagnostics-c4e-b2a.yml"],
            "removed": [], "mode_changes": [],
        }
        return doc, static

    def historical_b2a_managed_stock(self):
        doc, static = self.historical_b2a_roslyn_loaded_stock()
        doc["rows"] = [row for row in doc["rows"] if row[0] != ".github/workflows/p0-fixed-carrier-preparation-roslyn-diagnostics-c4e-b2a.yml"]
        doc["transition"] = {
            "before_shape_sha256": "e7a7cfa4f3b567fa46e38631347825dd49cdbf5cd24894d355f2681a036afae5",
            "current_shape_sha256": "3c7b782f012c317091550855e5c62154f0604fef4ad767dfad3b5ba2efdaff72",
            "added": [".github/workflows/p0-fixed-carrier-preparation-managed-stock-c4e-b2a.yml"],
            "removed": [], "mode_changes": [],
        }
        return doc, static

    def historical_common_m1_msix(self):
        doc, static = self.historical_b2a_managed_stock()
        doc["rows"] = [row for row in doc["rows"] if row[0] != ".github/workflows/p0-fixed-carrier-preparation-managed-stock-c4e-b2a.yml"]
        doc["transition"] = {
            "before_shape_sha256": "1c9c2ef79cb5a9f69162ff6cec2d28e25c62cc2e1df2511009ca0ffbc5bf4650",
            "current_shape_sha256": "e7a7cfa4f3b567fa46e38631347825dd49cdbf5cd24894d355f2681a036afae5",
            "added": [
                "tools/ci/flitz_source_policy_v2.py",
                "tools/ci/test_flitz_source_policy_v2.py",
                "tools/flitzfs_private_msix_assets.py",
                "tools/flitzfs_private_msix_prepack.py",
                "tools/flitzfs_private_msix_readback.py",
                "tools/test_flitzfs_private_msix_prepack.py",
                "tools/test_flitzfs_private_msix_readback.py",
            ],
            "removed": [], "mode_changes": [],
        }
        return doc, static

    def historical_common_ui105(self):
        doc, static = self.historical_common_m1_msix()
        paths = {
            "tools/ci/flitz_source_policy_v2.py",
            "tools/ci/test_flitz_source_policy_v2.py",
            "tools/flitzfs_private_msix_assets.py",
            "tools/flitzfs_private_msix_prepack.py",
            "tools/flitzfs_private_msix_readback.py",
            "tools/test_flitzfs_private_msix_prepack.py",
            "tools/test_flitzfs_private_msix_readback.py",
        }
        doc["rows"] = [row for row in doc["rows"] if row[0] not in paths]
        doc["transition"] = {
            "before_shape_sha256": "7343b8a220a8660c89ab2616473a037a5cfa48bc6cc0003d6fcbff684bf17916",
            "current_shape_sha256": "1c9c2ef79cb5a9f69162ff6cec2d28e25c62cc2e1df2511009ca0ffbc5bf4650",
            "added": [
                "tools/ci/flitz_store_ui_selector.py",
                "tools/ci/test_flitz_store_ui_selector.py",
            ],
            "removed": [], "mode_changes": [],
        }
        return doc, static

    def historical_b2a_inert_stock(self):
        doc, static = self.historical_common_ui105()
        paths = {"tools/ci/flitz_store_ui_selector.py", "tools/ci/test_flitz_store_ui_selector.py"}
        doc["rows"] = [row for row in doc["rows"] if row[0] not in paths]
        doc["transition"] = {
            "before_shape_sha256": "c2848ed76c66bbf0c33f7982a344d17c8b2500780769a510675a24d4943055e5",
            "current_shape_sha256": "7343b8a220a8660c89ab2616473a037a5cfa48bc6cc0003d6fcbff684bf17916",
            "added": [".github/workflows/p0-fixed-carrier-preparation-stock-metadata-c4e-b2a.yml"],
            "removed": [], "mode_changes": [],
        }
        return doc, static

    def historical_private_msix_stock(self):
        doc, static = self.historical_b2a_inert_stock()
        doc["rows"] = [row for row in doc["rows"] if row[0] != ".github/workflows/p0-fixed-carrier-preparation-stock-metadata-c4e-b2a.yml"]
        doc["transition"] = {
            "before_shape_sha256": "d6d5322d4df0eb2646705559f4299e52e37a695dbf8ffeca948f62b8aa155f2f",
            "current_shape_sha256": "c2848ed76c66bbf0c33f7982a344d17c8b2500780769a510675a24d4943055e5",
            "added": [".github/workflows/private-msix-stock-x64-metadata.yml"],
            "removed": [], "mode_changes": [],
        }
        return doc, static

    def historical_common_store_preflight(self):
        doc, static = self.historical_private_msix_stock()
        doc["rows"] = [row for row in doc["rows"] if row[0] != ".github/workflows/private-msix-stock-x64-metadata.yml"]
        doc["transition"] = {
            "before_shape_sha256": "8ba31e6f4693cef282c185ffe400235a15191f0212c7931b2cc7389e3ce56a76",
            "current_shape_sha256": "d6d5322d4df0eb2646705559f4299e52e37a695dbf8ffeca948f62b8aa155f2f",
            "added": [
                ".github/workflows/flitz-store-preflight.yml",
                "tools/ci/flitz_security_current_held.py",
                "tools/ci/flitz_security_current_held_bootstrap.py",
                "tools/ci/flitz_store_preflight.py",
                "tools/ci/flitz_store_preflight_hosted.py",
                "tools/ci/flitz_store_preflight_native_route.py",
                "tools/ci/test_flitz_security_current_held.py",
                "tools/ci/test_flitz_store_preflight.py",
                "tools/ci/test_flitz_store_preflight_hosted.py",
                "tools/ci/test_flitz_store_preflight_native_route.py",
            ], "removed": [], "mode_changes": [],
        }
        return doc, static

    def historical_common_store_graph(self):
        doc, static = self.historical_common_store_preflight()
        paths = {
            ".github/workflows/flitz-store-preflight.yml",
            "tools/ci/flitz_security_current_held.py",
            "tools/ci/flitz_security_current_held_bootstrap.py",
            "tools/ci/flitz_store_preflight.py",
            "tools/ci/flitz_store_preflight_hosted.py",
            "tools/ci/flitz_store_preflight_native_route.py",
            "tools/ci/test_flitz_security_current_held.py",
            "tools/ci/test_flitz_store_preflight.py",
            "tools/ci/test_flitz_store_preflight_hosted.py",
            "tools/ci/test_flitz_store_preflight_native_route.py",
        }
        doc["rows"] = [row for row in doc["rows"] if row[0] not in paths]
        doc["transition"] = {
            "before_shape_sha256": "e10482a443146fe6410ccb17cac130847ff5a3246164933e2c9a08a9bd91f9be",
            "current_shape_sha256": "8ba31e6f4693cef282c185ffe400235a15191f0212c7931b2cc7389e3ce56a76",
            "added": [
                "tools/ci/flitz_configured_route_adapter.py",
                "tools/ci/flitz_private_store_evidence.py",
                "tools/ci/flitz_store_audit_contract.py",
                "tools/ci/flitz_store_audit_matrix.json",
                "tools/ci/flitz_store_audit_policy.py",
                "tools/ci/flitz_store_audit_security.py",
                "tools/ci/test_flitz_configured_route_adapter.py",
                "tools/ci/test_flitz_private_store_evidence.py",
                "tools/ci/test_flitz_store_audit_policy.py",
                "tools/ci/test_flitz_store_audit_security.py",
            ], "removed": [], "mode_changes": [],
        }
        return doc, static

    def historical_common_current_receipt(self):
        doc, static = self.historical_common_store_graph()
        paths = {
            "tools/ci/flitz_configured_route_adapter.py",
            "tools/ci/flitz_private_store_evidence.py",
            "tools/ci/flitz_store_audit_contract.py",
            "tools/ci/flitz_store_audit_matrix.json",
            "tools/ci/flitz_store_audit_policy.py",
            "tools/ci/flitz_store_audit_security.py",
            "tools/ci/test_flitz_configured_route_adapter.py",
            "tools/ci/test_flitz_private_store_evidence.py",
            "tools/ci/test_flitz_store_audit_policy.py",
            "tools/ci/test_flitz_store_audit_security.py",
        }
        doc["rows"] = [row for row in doc["rows"] if row[0] not in paths]
        doc["transition"] = {
            "before_shape_sha256": "1cf25d616c587dc7c4d4345099429972ecdce08a9832b35ee883ecc36fe40056",
            "current_shape_sha256": "e10482a443146fe6410ccb17cac130847ff5a3246164933e2c9a08a9bd91f9be",
            "added": [
                "tools/ci/flitz_security_current_receipt.py",
                "tools/ci/test_flitz_security_current_receipt.py",
            ], "removed": [], "mode_changes": [],
        }
        return doc, static

    def historical_common_event_msix(self):
        doc, static = self.historical_common_current_receipt()
        paths = {
            "tools/ci/flitz_security_current_receipt.py",
            "tools/ci/test_flitz_security_current_receipt.py",
        }
        doc["rows"] = [row for row in doc["rows"] if row[0] not in paths]
        doc["transition"] = {
            "before_shape_sha256": "749723f1c6d6dbb3cf2376c7d0300ef0baf4186d3fbcab93acf4034c0850447f",
            "current_shape_sha256": "1cf25d616c587dc7c4d4345099429972ecdce08a9832b35ee883ecc36fe40056",
            "added": [
                "tools/ci/flitz_security_event_route.py",
                "tools/ci/test_flitz_security_event_route.py",
                "tools/flitzfs_private_msix_fixture.py",
                "tools/test_flitzfs_private_msix_fixture.py",
            ], "removed": [], "mode_changes": [],
        }
        return doc, static

    def historical_common_r1c(self):
        doc, static = self.historical_common_event_msix()
        paths = {
            "tools/ci/flitz_security_event_route.py",
            "tools/ci/test_flitz_security_event_route.py",
            "tools/flitzfs_private_msix_fixture.py",
            "tools/test_flitzfs_private_msix_fixture.py",
        }
        doc["rows"] = [row for row in doc["rows"] if row[0] not in paths]
        doc["transition"] = {
            "before_shape_sha256": "e985f38b49f1247a192e4040669b8d7667a4b5cc1f7e0bfa83f71bbedda46475",
            "current_shape_sha256": "749723f1c6d6dbb3cf2376c7d0300ef0baf4186d3fbcab93acf4034c0850447f",
            "added": [
                "tools/ci/flitz_security_route.py",
                "tools/ci/test_flitz_security_route.py",
            ], "removed": [], "mode_changes": [],
        }
        return doc, static

    def historical_c21(self):
        doc, static = self.historical_common_r1c()
        paths = {
            "tools/ci/flitz_security_route.py",
            "tools/ci/test_flitz_security_route.py",
        }
        doc["rows"] = [row for row in doc["rows"] if row[0] not in paths]
        doc["transition"] = {
            "before_shape_sha256": "0b4a2b87734a9138abc5c8b6f1eba22096a05070db947068c37f49e70e9b173e",
            "current_shape_sha256": "e985f38b49f1247a192e4040669b8d7667a4b5cc1f7e0bfa83f71bbedda46475",
            "added": [
                ".github/workflows/p0-fixed-carrier-independent-anchor-stage-c4e.yml",
                "tests/h10_c4e_anchor_transport.hpp",
                "tests/h10_c4e_native_anchor.hpp",
                "tests/h10_c4e_native_anchor_scenario.hpp",
                "tests/h10c4e/CMakeLists.txt",
                "tests/hosted_h10_c4e_native_anchor.cpp",
                "tools/ci/qualify_hosted_independent_anchor_stage_c4e.py",
            ], "removed": [], "mode_changes": [],
        }
        return doc, static

    def historical_c20(self):
        doc, static = self.historical_c21()
        material_paths = {path for path, _ in M.H10_STAGE_C4E_B1_ADDITIONS}
        paths = material_paths | {
            ".github/workflows/p0-fixed-carrier-independent-anchor-stage-c4e.yml",
            "tools/ci/qualify_hosted_independent_anchor_stage_c4e.py",
        }
        static["schema"] = "flitz-fs-clang-l0-material-enrollment-v18"
        del static["configuration"]["h10_stage_c4e_b1_additions"]
        for role in ("material", "conventional", "cmake"):
            static[role] = [row for row in static[role] if row[0] not in material_paths]
        doc["rows"] = [row for row in doc["rows"] if row[0] not in paths]
        doc["transition"] = {
            "before_shape_sha256": "cd1369b9d0186f2be17fb7c26802df0c7c36ccd8dd16ac07a144715616ad03e8",
            "current_shape_sha256": "0b4a2b87734a9138abc5c8b6f1eba22096a05070db947068c37f49e70e9b173e",
            "added": [
                "tests/h10_c4e_anchor_model.hpp",
                "tests/hosted_h10_c4e_anchor_model_controls.cpp",
            ], "removed": [], "mode_changes": [],
        }
        return doc, static

    def historical_c19(self):
        doc, static = self.historical_c20()
        paths = {path for path, _ in M.H10_STAGE_C4E_A1_ADDITIONS}
        static["schema"] = "flitz-fs-clang-l0-material-enrollment-v17"
        del static["configuration"]["h10_stage_c4e_a1_additions"]
        for role in ("material", "conventional"):
            static[role] = [row for row in static[role] if row[0] not in paths]
        doc["rows"] = [row for row in doc["rows"] if row[0] not in paths]
        doc["transition"] = {
            "before_shape_sha256": "f45d160134bb95eaab5b1088656f5790de3324c64b34881f20f04503d5db914a",
            "current_shape_sha256": "cd1369b9d0186f2be17fb7c26802df0c7c36ccd8dd16ac07a144715616ad03e8",
            "added": [
                ".github/workflows/p0-fixed-carrier-durable-receipt-stage-c4d.yml",
                "tests/h10_c4d_native_protected_witness.hpp",
                "tests/h10_c4d_native_witness_scenario.hpp",
                "tests/h10_c4d_protected_witness_transport.hpp",
                "tests/h10_c4d_witness_model.hpp",
                "tests/h10c4d/CMakeLists.txt",
                "tests/hosted_h10_c4d_native_protected_witness.cpp",
                "tests/hosted_h10_c4d_witness_model_controls.cpp",
                "tools/ci/qualify_hosted_protected_witness_stage_c4d.py",
            ], "removed": [], "mode_changes": [],
        }
        return doc, static

    def historical_c18(self):
        doc, static = self.historical_c19()
        material_paths = {path for path, _ in M.H10_STAGE_C4D_ADDITIONS}
        paths = material_paths | {
            ".github/workflows/p0-fixed-carrier-durable-receipt-stage-c4d.yml",
            "tools/ci/qualify_hosted_protected_witness_stage_c4d.py",
        }
        static["schema"] = "flitz-fs-clang-l0-material-enrollment-v16"
        del static["configuration"]["h10_stage_c4d_additions"]
        for role in ("material", "conventional", "cmake"):
            static[role] = [row for row in static[role] if row[0] not in material_paths]
        doc["rows"] = [row for row in doc["rows"] if row[0] not in paths]
        doc["transition"] = {
            "before_shape_sha256": "d5918125524e8e380820b34cadb7172bee30a13c2d856cc0937666db902d8472",
            "current_shape_sha256": "f45d160134bb95eaab5b1088656f5790de3324c64b34881f20f04503d5db914a",
            "added": [
                ".github/workflows/p0-h10-local-bridge-stage-c4c-arm64.yml",
                ".github/workflows/p0-h10-local-bridge-stage-c4c-x64.yml",
                "tests/h10_c4c_controller_side.hpp",
                "tests/h10_c4c_controller_transport.hpp",
                "tests/h10_c4c_final_cold.hpp",
                "tests/h10_c4c_initial_cold.hpp",
                "tests/h10_c4c_journal_process.hpp",
                "tests/h10_c4c_journal_roles.hpp",
                "tests/h10_c4c_journal_transport.hpp",
                "tests/h10_c4c_mounted_journal.hpp",
                "tests/h10c4c/CMakeLists.txt",
                "tools/ci/build_windows_h10_local_bridge_stage_c4c.ps1",
                "tools/ci/p0_h10_local_bridge_stage_c4c_arm64.ps1",
                "tools/ci/p0_h10_local_bridge_stage_c4c_x64.ps1",
                "tools/ci/prepare_hosted_h10_c4c_arm64_cmake.py",
            ], "removed": [], "mode_changes": [],
        }
        return doc, static

    def historical_dashboard(self):
        doc, static = self.historical_c18()
        material_paths = {path for path, _ in M.H10_STAGE_C4C_ADDITIONS}
        paths = material_paths | {
            ".github/workflows/p0-h10-local-bridge-stage-c4c-arm64.yml",
            ".github/workflows/p0-h10-local-bridge-stage-c4c-x64.yml",
            "tools/ci/build_windows_h10_local_bridge_stage_c4c.ps1",
            "tools/ci/p0_h10_local_bridge_stage_c4c_arm64.ps1",
            "tools/ci/p0_h10_local_bridge_stage_c4c_x64.ps1",
            "tools/ci/prepare_hosted_h10_c4c_arm64_cmake.py",
        }
        static["schema"] = "flitz-fs-clang-l0-material-enrollment-v15"
        del static["configuration"]["h10_stage_c4c_additions"]
        for role in ("material", "conventional", "cmake"):
            static[role] = [row for row in static[role] if row[0] not in material_paths]
        doc["rows"] = [row for row in doc["rows"] if row[0] not in paths]
        doc["transition"] = {
            "before_shape_sha256": "1ab22a86076663143b692c7d03d1891f38480b18280612bd339c6e813f872c37",
            "current_shape_sha256": "d5918125524e8e380820b34cadb7172bee30a13c2d856cc0937666db902d8472",
            "added": list(R.DASHBOARD_GATE_INPUTS), "removed": [], "mode_changes": [],
        }
        return doc, static

    def historical_c17(self):
        doc, static = self.historical_dashboard()
        paths = {
            "tools/ci/flitz_full_configured_sarif.py",
            "tools/ci/test_flitz_full_configured_sarif.py",
        }
        doc["rows"] = [row for row in doc["rows"] if row[0] not in paths]
        doc["transition"] = {
            "before_shape_sha256": "40e01701921419a5d2ffa7a0e63acfeaf11c7004d6f9ed9a9f112631e2701031",
            "current_shape_sha256": "1ab22a86076663143b692c7d03d1891f38480b18280612bd339c6e813f872c37",
            "added": [
                ".github/workflows/p0-fixed-carrier-durable-receipt-stage-c4b.yml",
                "tests/h10_c4_durable_receipt.hpp",
                "tests/h10_c4b_journal_transport.hpp",
                "tests/h10_c4b_native_journal.hpp",
                "tests/h10c4b/CMakeLists.txt",
                "tests/hosted_h10_c4_durable_receipt_controls.cpp",
                "tests/hosted_h10_c4b_native_journal.cpp",
                "tools/ci/qualify_hosted_durable_receipt_stage_c4b.py",
            ], "removed": [], "mode_changes": [],
        }
        return doc, static

    def historical_c16(self):
        doc, static = self.historical_c17()
        material_paths = {path for path, _ in M.H10_STAGE_C4B_ADDITIONS}
        paths = material_paths | {
            ".github/workflows/p0-fixed-carrier-durable-receipt-stage-c4b.yml",
            "tools/ci/qualify_hosted_durable_receipt_stage_c4b.py",
        }
        static["schema"] = "flitz-fs-clang-l0-material-enrollment-v14"
        del static["configuration"]["h10_stage_c4b_additions"]
        for role in ("material", "conventional", "cmake"):
            static[role] = [row for row in static[role] if row[0] not in material_paths]
        doc["rows"] = [row for row in doc["rows"] if row[0] not in paths]
        doc["transition"] = {
            "before_shape_sha256": "8094cf0594290255806430c30c06339aed85dbdabffc0db1a9acf8cf30f78465",
            "current_shape_sha256": "40e01701921419a5d2ffa7a0e63acfeaf11c7004d6f9ed9a9f112631e2701031",
            "added": [
                ".github/workflows/p0-h10-local-bridge-stage-c3-arm64.yml",
                ".github/workflows/p0-h10-local-bridge-stage-c3-x64.yml",
                "tests/h10c3/CMakeLists.txt",
                "tools/ci/build_windows_h10_local_bridge_stage_c3.ps1",
                "tools/ci/p0_h10_local_bridge_stage_c3_arm64.ps1",
                "tools/ci/p0_h10_local_bridge_stage_c3_x64.ps1",
                "tools/ci/prepare_hosted_h10_c3_arm64_cmake.py",
            ], "removed": [], "mode_changes": [],
        }
        return doc, static

    def historical_c15(self):
        doc, static = self.historical_c16()
        material_paths = {path for path, _ in M.H10_STAGE_C3_ADDITIONS}
        paths = material_paths | {
            ".github/workflows/p0-h10-local-bridge-stage-c3-arm64.yml",
            ".github/workflows/p0-h10-local-bridge-stage-c3-x64.yml",
            "tools/ci/build_windows_h10_local_bridge_stage_c3.ps1",
            "tools/ci/p0_h10_local_bridge_stage_c3_arm64.ps1",
            "tools/ci/p0_h10_local_bridge_stage_c3_x64.ps1",
            "tools/ci/prepare_hosted_h10_c3_arm64_cmake.py",
        }
        static["schema"] = "flitz-fs-clang-l0-material-enrollment-v13"
        del static["configuration"]["h10_stage_c3_additions"]
        for role in ("material", "conventional", "cmake"):
            static[role] = [row for row in static[role] if row[0] not in material_paths]
        doc["rows"] = [row for row in doc["rows"] if row[0] not in paths]
        doc["transition"] = {
            "before_shape_sha256": "f3dce0ffc7506604bc78908656d8cb00da8dd59a7c2d47e47ae44a8bebc97822",
            "current_shape_sha256": "8094cf0594290255806430c30c06339aed85dbdabffc0db1a9acf8cf30f78465",
            "added": [
                ".github/workflows/p0-h10-local-bridge-stage-c2-arm64.yml",
                ".github/workflows/p0-h10-local-bridge-stage-c2-x64.yml",
                "tests/h10c2/CMakeLists.txt",
                "tools/ci/build_windows_h10_local_bridge_stage_c2.ps1",
                "tools/ci/p0_h10_local_bridge_stage_c2_arm64.ps1",
                "tools/ci/p0_h10_local_bridge_stage_c2_x64.ps1",
                "tools/ci/prepare_hosted_h10_c2_arm64_cmake.py",
            ], "removed": [], "mode_changes": [],
        }
        return doc, static

    def historical_c14(self):
        doc, static = self.historical_c15()
        material_paths = {path for path, _ in M.H10_STAGE_C2_ADDITIONS}
        paths = material_paths | {
            ".github/workflows/p0-h10-local-bridge-stage-c2-arm64.yml",
            ".github/workflows/p0-h10-local-bridge-stage-c2-x64.yml",
            "tools/ci/build_windows_h10_local_bridge_stage_c2.ps1",
            "tools/ci/p0_h10_local_bridge_stage_c2_arm64.ps1",
            "tools/ci/p0_h10_local_bridge_stage_c2_x64.ps1",
            "tools/ci/prepare_hosted_h10_c2_arm64_cmake.py",
        }
        static["schema"] = "flitz-fs-clang-l0-material-enrollment-v12"
        del static["configuration"]["h10_stage_c2_additions"]
        for role in ("material", "conventional", "cmake"):
            static[role] = [row for row in static[role] if row[0] not in material_paths]
        doc["rows"] = [row for row in doc["rows"] if row[0] not in paths]
        doc["transition"] = {
            "before_shape_sha256": "16301d6e47ceea3d8ff62774dbcd046418ca5964f28ef820df7712b67da98766",
            "current_shape_sha256": "f3dce0ffc7506604bc78908656d8cb00da8dd59a7c2d47e47ae44a8bebc97822",
            "added": [
                ".github/workflows/p0-h10-local-bridge-stage-c1-arm64.yml",
                ".github/workflows/p0-h10-local-bridge-stage-c1-x64.yml",
                "src/windows/fixed_carrier_controller_observer.hpp",
                "tests/h10_transfer_stage_c1_controls.hpp",
                "tests/h10_transfer_stage_c1_transport.hpp",
                "tests/h10c1/CMakeLists.txt",
                "tools/ci/build_windows_h10_local_bridge_stage_c1.ps1",
                "tools/ci/p0_h10_local_bridge_stage_c1_arm64.ps1",
                "tools/ci/p0_h10_local_bridge_stage_c1_x64.ps1",
                "tools/ci/prepare_hosted_h10_c1_arm64_cmake.py",
            ], "removed": [], "mode_changes": [],
        }
        return doc, static

    def historical_c13(self):
        doc, static = self.historical_c14()
        material_paths = {path for path, _ in M.H10_STAGE_C1_ADDITIONS}
        paths = material_paths | {
            ".github/workflows/p0-h10-local-bridge-stage-c1-arm64.yml",
            ".github/workflows/p0-h10-local-bridge-stage-c1-x64.yml",
            "tools/ci/build_windows_h10_local_bridge_stage_c1.ps1",
            "tools/ci/p0_h10_local_bridge_stage_c1_arm64.ps1",
            "tools/ci/p0_h10_local_bridge_stage_c1_x64.ps1",
            "tools/ci/prepare_hosted_h10_c1_arm64_cmake.py",
        }
        static["schema"] = "flitz-fs-clang-l0-material-enrollment-v11"
        del static["configuration"]["h10_stage_c1_additions"]
        for role in ("material", "conventional", "cmake"):
            static[role] = [row for row in static[role] if row[0] not in material_paths]
        doc["rows"] = [row for row in doc["rows"] if row[0] not in paths]
        doc["transition"] = {
            "before_shape_sha256": "fa263ed22df18517ecb9781db2033f21e00119db9deb83782ffdc3ebb408b461",
            "current_shape_sha256": "16301d6e47ceea3d8ff62774dbcd046418ca5964f28ef820df7712b67da98766",
            "added": [
                ".github/workflows/p0-h10-local-bridge-stage-b2-arm64.yml",
                ".github/workflows/p0-h10-local-bridge-stage-b2-x64.yml",
                "tests/h10_transfer_stage_b2_backing.hpp",
                "tests/h10_transfer_stage_b2_fixture.cpp",
                "tests/h10_transfer_stage_b2_trace.hpp",
                "tests/h10_transfer_stage_b2_trace_controls.hpp",
                "tests/h10_transfer_stage_b2_transport.hpp",
                "tests/h10b2/CMakeLists.txt",
                "tools/ci/build_windows_h10_local_bridge_stage_b2.ps1",
                "tools/ci/p0_h10_local_bridge_stage_b2_arm64.ps1",
                "tools/ci/p0_h10_local_bridge_stage_b2_x64.ps1",
                "tools/ci/prepare_hosted_h10_b2_arm64_cmake.py",
            ], "removed": [], "mode_changes": [],
        }
        return doc, static

    def historical_c12(self):
        doc, static = self.historical_c13()
        material_paths = {path for path, _ in M.H10_STAGE_B2_ADDITIONS}
        paths = material_paths | {
            ".github/workflows/p0-h10-local-bridge-stage-b2-arm64.yml",
            ".github/workflows/p0-h10-local-bridge-stage-b2-x64.yml",
            "tools/ci/build_windows_h10_local_bridge_stage_b2.ps1",
            "tools/ci/p0_h10_local_bridge_stage_b2_arm64.ps1",
            "tools/ci/p0_h10_local_bridge_stage_b2_x64.ps1",
            "tools/ci/prepare_hosted_h10_b2_arm64_cmake.py",
        }
        static["schema"] = "flitz-fs-clang-l0-material-enrollment-v10"
        del static["configuration"]["h10_stage_b2_additions"]
        for role in ("material", "conventional", "cmake"):
            static[role] = [row for row in static[role] if row[0] not in material_paths]
        doc["rows"] = [row for row in doc["rows"] if row[0] not in paths]
        doc["transition"] = {
            "before_shape_sha256": "23ba053c8f00b4b6ea810d2f5ef1cce26631e2c891daf7726897a8f15196a7b0",
            "current_shape_sha256": "fa263ed22df18517ecb9781db2033f21e00119db9deb83782ffdc3ebb408b461",
            "added": [
                ".github/workflows/p0-fixed-carrier-output-transfer-stage-b1.yml",
                "src/windows/fixed_carrier_output_transfer.hpp",
                "tests/h10_transfer_output_stage_b1.hpp",
                "tests/h10_transfer_output_stage_b1_fixture.cpp",
                "tests/h10b/CMakeLists.txt",
                "tools/ci/qualify_hosted_output_transfer_stage_b1.py",
            ], "removed": [], "mode_changes": [],
        }
        return doc, static

    def historical_c11(self):
        doc, static = self.historical_c12()
        material_paths = {path for path, _ in M.H10_STAGE_B1_ADDITIONS}
        paths = material_paths | {".github/workflows/p0-fixed-carrier-output-transfer-stage-b1.yml",
                                 "tools/ci/qualify_hosted_output_transfer_stage_b1.py"}
        static["schema"] = "flitz-fs-clang-l0-material-enrollment-v9"
        del static["configuration"]["h10_stage_b1_additions"]
        for role in ("material", "conventional", "cmake"):
            static[role] = [row for row in static[role] if row[0] not in material_paths]
        doc["rows"] = [row for row in doc["rows"] if row[0] not in paths]
        doc["transition"] = {
            "before_shape_sha256": "e37e922869304e0fd1368aab9d39e3f2123c79945e86a7d5ab9128b0b79df9bb",
            "current_shape_sha256": "23ba053c8f00b4b6ea810d2f5ef1cce26631e2c891daf7726897a8f15196a7b0",
            "added": ["docs/P0_LOCAL_BRIDGE_ROADMAP.md"], "removed": [], "mode_changes": [],
        }
        return doc, static

    def historical_c10(self):
        doc, static = self.historical_c11()
        path = "docs/P0_LOCAL_BRIDGE_ROADMAP.md"
        doc["rows"] = [row for row in doc["rows"] if row[0] != path]
        doc["transition"] = {
            "before_shape_sha256": "2cdb5012362dca498fb2908d73dbb24bb2042ab928927fdadc9fd2e929942d32",
            "current_shape_sha256": "e37e922869304e0fd1368aab9d39e3f2123c79945e86a7d5ab9128b0b79df9bb",
            "added": sorted({path for path, _ in M.H10_STAGE_A_ADDITIONS} | {
                ".github/workflows/p0-fixed-carrier-transfer-stage-a.yml",
                "tools/ci/qualify_hosted_transfer_stage_a.py",
            }), "removed": [], "mode_changes": [],
        }
        return doc, static

    def historical_c9(self):
        doc, static = self.historical_c10()
        material_paths = {path for path, _ in M.H10_STAGE_A_ADDITIONS}
        paths = material_paths | {".github/workflows/p0-fixed-carrier-transfer-stage-a.yml",
                                 "tools/ci/qualify_hosted_transfer_stage_a.py"}
        static["schema"] = "flitz-fs-clang-l0-material-enrollment-v8"
        del static["configuration"]["h10_stage_a_additions"]
        for role in ("material", "conventional", "cmake"):
            static[role] = [row for row in static[role] if row[0] not in material_paths]
        doc["rows"] = [row for row in doc["rows"] if row[0] not in paths]
        doc["transition"] = {
            "before_shape_sha256": "bee9be1ce43aa14eb0adb358b73b11e1babba17739ef5e622353297e5f6df693",
            "current_shape_sha256": "2cdb5012362dca498fb2908d73dbb24bb2042ab928927fdadc9fd2e929942d32",
            "added": M.BRIDGE_HEADER_ADDITIONS, "removed": [], "mode_changes": [],
        }
        return doc, static

    def historical_c8(self):
        doc, static = self.historical_c9()
        path = M.BRIDGE_HEADER_ADDITIONS[0]
        static["schema"] = "flitz-fs-clang-l0-material-enrollment-v7"
        del static["configuration"]["bridge_header_additions"]
        for role in ("material", "conventional"):
            static[role] = [row for row in static[role] if row[0] != path]
        doc["rows"] = [row for row in doc["rows"] if row[0] != path]
        doc["transition"] = {
            "before_shape_sha256": "fb56b9e9e8cf64ab0d912289a04c40c0ebabdbfedab5455387044f6fd819fc70",
            "current_shape_sha256": "bee9be1ce43aa14eb0adb358b73b11e1babba17739ef5e622353297e5f6df693",
            "added": sorted({path for path, _ in M.AEAD_STRUCTURAL_ADDITIONS} | {
                "tests/aead/README.md", "tools/store_manifest_eligibility.py",
                "tools/test_store_manifest_eligibility.py", "docs/STORE_MANIFEST_ELIGIBILITY.md",
            }), "removed": [], "mode_changes": [],
        }
        return doc, static

    def historical_c7(self):
        doc, static = self.historical_c8()
        static["schema"] = "flitz-fs-clang-l0-material-enrollment-v6"
        del static["configuration"]["aead_structural_additions"]
        material_paths = {path for path, _ in M.AEAD_STRUCTURAL_ADDITIONS}
        for role in ("material", "conventional", "cmake"):
            static[role] = [row for row in static[role] if row[0] not in material_paths]
        added = material_paths | {"tests/aead/README.md", "tools/store_manifest_eligibility.py",
                                  "tools/test_store_manifest_eligibility.py",
                                  "docs/STORE_MANIFEST_ELIGIBILITY.md"}
        doc["rows"] = [row for row in doc["rows"] if row[0] not in added]
        doc["transition"] = {
            "before_shape_sha256": "73dad37cffd86f247714ede8f08465efabe3b8b31dcb838fabc2f256df85422b",
            "current_shape_sha256": "fb56b9e9e8cf64ab0d912289a04c40c0ebabdbfedab5455387044f6fd819fc70",
            "added": [".github/workflows/p0-fixed-carrier-seed-export-push.yml"],
            "removed": [], "mode_changes": [],
        }
        return doc, static

    def historical_v6(self):
        doc, static = self.historical_c7()
        path = ".github/workflows/p0-fixed-carrier-seed-export-push.yml"
        doc["rows"] = [row for row in doc["rows"] if row[0] != path]
        doc["transition"] = {
            "before_shape_sha256": "6ecca6a8bac2a15020994bd0008777cbb9f2931f63f2faa71f2a63001a22f46b",
            "current_shape_sha256": "73dad37cffd86f247714ede8f08465efabe3b8b31dcb838fabc2f256df85422b",
            "added": ["docs/STORE_PRIVACY_READINESS.md", M.H9B_HEADER_ADDITIONS[0]],
            "removed": [], "mode_changes": [],
        }
        return doc, static

    def historical_v5(self):
        doc, static = self.historical_v6()
        static["schema"] = "flitz-fs-clang-l0-material-enrollment-v5"
        del static["configuration"]["worker_transport_header_additions"]
        header = M.H9B_HEADER_ADDITIONS[0]
        for role in ("material", "conventional"):
            static[role] = [row for row in static[role] if row[0] != header]
        doc["rows"] = [row for row in doc["rows"] if row[0] not in {header, "docs/STORE_PRIVACY_READINESS.md"}]
        doc["transition"] = {
          "before_shape_sha256": "6474d05b140ceb498a98ef9b4f1cb8def9ec2f4aa201dcd0e6ae559a7e05ab4f",
          "current_shape_sha256": "6ecca6a8bac2a15020994bd0008777cbb9f2931f63f2faa71f2a63001a22f46b",
          "added": [
            ".github/workflows/p0-fixed-carrier-detached-group.yml",
            "include/flitz/commerce/store_entitlement_gate.hpp",
            "tests/commerce/CMakeLists.txt",
            "tests/commerce/README.md",
            "tests/store_entitlement_gate_tests.cpp",
            "tools/ci/qualify_hosted_detached_group.py"
          ],
          "removed": [],
          "mode_changes": []
        }
        return doc, static

    def historical_v4(self):
        doc, static = self.historical_v5()
        static["schema"] = "flitz-fs-clang-l0-material-enrollment-v4"
        del static["configuration"]["standalone_additions"]
        material_paths = {path for path, _ in M.STANDALONE_ADDITIONS}
        for role in ("material", "conventional", "cmake"):
            static[role] = [row for row in static[role] if row[0] not in material_paths]
        paths = material_paths | {".github/workflows/p0-fixed-carrier-detached-group.yml",
                                  "tests/commerce/README.md",
                                  "tools/ci/qualify_hosted_detached_group.py"}
        doc["rows"] = [row for row in doc["rows"] if row[0] not in paths]
        doc["transition"] = {
            "before_shape_sha256": "11cb7068deb746f3576acdabdd9eacf6d5229ee626fdb3f3574474acda17c475",
            "current_shape_sha256": "6474d05b140ceb498a98ef9b4f1cb8def9ec2f4aa201dcd0e6ae559a7e05ab4f",
            "added": M.H8_HEADER_ADDITIONS, "removed": [], "mode_changes": [],
        }
        return doc, static

    def test_exact_coverage_summary_current_two_role_transition(self):
        self.assertEqual(summary_qa_prior_route_policy(SUMMARY_POLICY), POLICY)
        doc = json.loads(SUMMARY_POLICY)
        rows, static, transition = R.decode_policy(SUMMARY_POLICY, STATIC, M, G)
        self.assertEqual((len(rows), len(static["material"]), len(static["excluded"])), (2361, 702, 3))
        self.assertEqual(sum(r[1] == "OTHER_SELECTED" for r in rows.values()), 1424)
        self.assertEqual(sum(r[1] == "GATE_INPUT" for r in rows.values()), 36)
        self.assertEqual(transition, SUMMARY_QA_TRANSITION)
        previous = leaves_for(self.coverage_doc, self.static)
        current = leaves_for(doc, self.static)
        self.assertEqual(set(current) - set(previous), set(SUMMARY_QA_ROUTE_ROLES))
        self.assertEqual(R.digest(R.shape_bytes(shape(previous))), transition["before_shape_sha256"])
        self.assertEqual(R.digest(R.shape_bytes(shape(current))), transition["current_shape_sha256"])
        changed_path(current, self.policy_role)
        result = self.classify(current, previous, doc, require_automatic=True)
        self.assertEqual((result["decision"], result["changed"], result["selected"],
                          result["docs"], result["shape_changed"]), ("PILOT", 3, 3, 0, True))
        self.assertEqual(result["roster"], sorted([[p, "ENROLLED_TRANSITION"] for p in SUMMARY_QA_ROUTE_ROLES]
                                                 + [[self.policy_role, "GATE_INPUT"]]))
        follow = dict(current)
        changed_path(follow, SUMMARY_QA_ROUTE_ROLES[0], b"next exact summary content")
        result = self.classify(follow, current, doc, require_automatic=True)
        self.assertEqual((result["decision"], result["changed"], result["shape_changed"]), ("PILOT", 1, False))

    def test_exact_coverage_summary_shape_and_inverse_refusals(self):
        doc = json.loads(SUMMARY_POLICY)
        previous = leaves_for(self.coverage_doc, self.static)
        current = leaves_for(doc, self.static)
        changed_path(current, self.policy_role)
        with self.assertRaisesRegex(ValueError, "HISTORICAL_REFERENCE_HOLD"):
            summary_qa_prior_route_policy(SUMMARY_POLICY + b" ")
        missing_policy = dict(current)
        missing_policy[self.policy_role] = previous[self.policy_role]
        self.rejected("route-transition", lambda: self.classify(missing_policy, previous, doc))
        extra = dict(current)
        extra["tools/ci/unreviewed_summary.py"] = ("100644", "blob", M.native("blob", b"unreviewed"))
        self.rejected("route-shape", lambda: self.classify(extra, previous, doc))
        missing = dict(current)
        del missing[SUMMARY_QA_ROUTE_ROLES[0]]
        self.rejected("route-shape", lambda: self.classify(missing, previous, doc))
        wrong = copy.deepcopy(doc)
        wrong["transition"]["before_shape_sha256"] = "0" * 64
        self.rejected("route-transition", lambda: self.classify(current, previous, wrong))
        malformed = copy.deepcopy(doc)
        next(row for row in malformed["rows"] if row[0] == SUMMARY_QA_ROUTE_ROLES[0])[2] = "MATERIAL"
        self.rejected("route-policy", lambda: self.classify(current, previous, malformed))

    def test_exact_coverage_qa_current_six_role_transition(self):
        rows, static, transition = R.decode_policy(POLICY, STATIC, M, G)
        self.assertEqual((len(rows), len(static["material"]), len(static["excluded"])), (2359, 702, 3))
        self.assertEqual(sum(r[1] == "OTHER_SELECTED" for r in rows.values()), 1422)
        self.assertEqual(sum(r[1] == "GATE_INPUT" for r in rows.values()), 36)
        self.assertEqual(transition, {'before_shape_sha256': '9293d03ddc3b7e8ad1f8404bb8d4a31c51a771d87bc5071b75295adfa5e7c677', 'current_shape_sha256': '55d7fd46c84dbaf7a41906fd1e2da561dc024c2cb0be2aece11773cebddaed71', 'added': ['.github/workflows/flitz-coverage.yml', 'tools/ci/flitz_coverage_config.json', 'tools/ci/flitz_coverage_produce.py', 'tools/ci/flitz_coverage_validate.py', 'tools/ci/test_flitz_coverage_produce.py', 'tools/ci/test_flitz_coverage_validate.py'], 'removed': [], 'mode_changes': []})
        previous = leaves_for(self.doc, self.static)
        current = leaves_for(self.coverage_doc, self.static)
        self.assertEqual(set(current) - set(previous), set(COVERAGE_QA_ROUTE_ROLES))
        self.assertEqual(R.digest(R.shape_bytes(shape(previous))), '9293d03ddc3b7e8ad1f8404bb8d4a31c51a771d87bc5071b75295adfa5e7c677')
        self.assertEqual(R.digest(R.shape_bytes(shape(current))), '55d7fd46c84dbaf7a41906fd1e2da561dc024c2cb0be2aece11773cebddaed71')
        changed_path(current, self.policy_role)
        result = self.classify(current, previous, self.coverage_doc, require_automatic=True)
        self.assertEqual((result["decision"], result["changed"], result["selected"],
                          result["docs"], result["shape_changed"]), ("PILOT", 7, 7, 0, True))
        self.assertEqual(result["roster"], sorted([[p, "ENROLLED_TRANSITION"] for p in COVERAGE_QA_ROUTE_ROLES]
                                                 + [[self.policy_role, "GATE_INPUT"]]))
        follow = dict(current)
        changed_path(follow, COVERAGE_QA_ROUTE_ROLES[0], b"next exact content")
        result = self.classify(follow, current, self.coverage_doc, require_automatic=True)
        self.assertEqual((result["decision"], result["changed"], result["shape_changed"]), ("PILOT", 1, False))
        missing_policy = dict(current)
        missing_policy[self.policy_role] = previous[self.policy_role]
        self.rejected("route-transition", lambda: self.classify(missing_policy, previous, self.coverage_doc))
        extra = dict(current)
        extra["tools/ci/unreviewed_coverage.py"] = ("100644", "blob", M.native("blob", b"unreviewed"))
        self.rejected("route-shape", lambda: self.classify(extra, previous, self.coverage_doc))
        wrong = copy.deepcopy(self.coverage_doc)
        wrong["transition"]["before_shape_sha256"] = "0" * 64
        self.rejected("route-transition", lambda: self.classify(current, previous, wrong))
        missing = dict(current)
        del missing[COVERAGE_QA_ROUTE_ROLES[0]]
        self.rejected("route-shape", lambda: self.classify(missing, previous, self.coverage_doc))
        malformed = copy.deepcopy(self.coverage_doc)
        next(row for row in malformed["rows"] if row[0] == COVERAGE_QA_ROUTE_ROLES[0])[2] = "MATERIAL"
        self.rejected("route-policy", lambda: self.classify(current, previous, malformed))

    def test_exact_real_policy_geometry(self):
        rows, static, transition = R.decode_policy(self.historical_policy, STATIC, M, G)
        self.assertEqual(len(rows), 2353)
        self.assertEqual(len(static["material"]), 702)
        self.assertEqual(len(static["excluded"]), 3)
        self.assertEqual(len(self.docs), 196)
        self.assertEqual(sum(r[1]=="GATE_INPUT" for r in rows.values()), 36)
        self.assertEqual(sum(r[1]=="OTHER_SELECTED" for r in rows.values()), 1416)
        self.assertEqual(transition["current_shape_sha256"],
                         R.digest(R.shape_bytes(shape(self.base))))

    def test_exact_provision_policy_enrollment_transition(self):
        # Reconstruct exact earlier v3 after removing the closed v5 and H8A additions.
        header = M.H8_HEADER_ADDITIONS[0]
        seed = M.PROVISION_ADDITIONS[0][1]
        doc, static = self.historical_v4()
        static["schema"] = "flitz-fs-clang-l0-material-enrollment-v3"
        del static["configuration"]["header_additions"]
        for role in ("material", "conventional"):
            static[role] = [row for row in static[role] if row[0] != header]
        doc["rows"] = [row for row in doc["rows"] if row[0] != header]
        current = leaves_for(doc, static)
        before = dict(current)
        del before[seed]
        doc["transition"] = {
            "before_shape_sha256": R.digest(R.shape_bytes(shape(before))),
            "current_shape_sha256": R.digest(R.shape_bytes(shape(current))),
            "added": [seed], "removed": [], "mode_changes": [],
        }
        self.assertEqual(doc["transition"]["before_shape_sha256"],
                         "62d85066ee8c675cf8d1f7acab241501f1e3048fdcb68c3f12f9454893423973")
        self.assertEqual(doc["transition"]["current_shape_sha256"],
                         "11cb7068deb746f3576acdabdd9eacf6d5229ee626fdb3f3574474acda17c475")
        for path in (self.gate_role, "LICENSING.md", self.policy_role,
                     "tools/ci/test_clang_public_push_gate.py", ".github/workflows/clang-fs-l0-configuration.yml"):
            changed_path(current, path)
        result = self.classify(current, before, doc, static_raw=encode(static))
        self.assertEqual((result["decision"],result["changed"],result["shape_changed"]),("PILOT",6,True))
        self.assertEqual(sum(r[1]=="ENROLLED_TRANSITION" for r in result["roster"]),1)
        self.assertIn([seed, "ENROLLED_TRANSITION"], result["roster"])

    def test_exact_h8_header_policy_enrollment_transition(self):
        header = M.H8_HEADER_ADDITIONS[0]
        doc, static = self.historical_v4()
        current = leaves_for(doc, static)
        before = dict(current)
        self.assertEqual(doc["transition"]["added"], [header])
        del before[header]
        self.assertEqual(R.digest(R.shape_bytes(shape(before))), doc["transition"]["before_shape_sha256"])
        self.assertEqual(R.digest(R.shape_bytes(shape(current))), doc["transition"]["current_shape_sha256"])
        for path in (self.gate_role, "LICENSING.md", self.policy_role,
                     "tools/ci/test_clang_public_push_route.py",
                     ".github/workflows/clang-fs-l0-configuration.yml"):
            changed_path(current, path)
        result = self.classify(current, before, doc, static_raw=encode(static))
        self.assertEqual((result["decision"],result["changed"],result["shape_changed"]),("PILOT",6,True))
        self.assertEqual(sum(r[1]=="ENROLLED_TRANSITION" for r in result["roster"]),1)
        self.assertIn([header, "ENROLLED_TRANSITION"], result["roster"])
        self.assertEqual(self.classify(self.content_change(header))["roster"], [[header, "MATERIAL"]])

    def test_exact_standalone_and_group_transition_is_selected(self):
        old_doc, old_static = self.historical_v4()
        before = leaves_for(old_doc, old_static)
        expected = sorted({path for path, _ in M.STANDALONE_ADDITIONS} | {
            ".github/workflows/p0-fixed-carrier-detached-group.yml",
            "tests/commerce/README.md",
            "tools/ci/qualify_hosted_detached_group.py",
        })
        doc, static = self.historical_v5()
        current = leaves_for(doc, static)
        self.assertEqual(doc["transition"]["added"], expected)
        self.assertEqual(doc["transition"]["before_shape_sha256"],
                         R.digest(R.shape_bytes(shape(before))))
        self.assertEqual(doc["transition"]["current_shape_sha256"],
                         R.digest(R.shape_bytes(shape(current))))
        for path in (self.policy_role, "LICENSING.md", "tools/ci/clang_fs_l0_material_enrollment.json"):
            changed_path(current, path)
        result = self.classify(current, before, doc, static_raw=encode(static))
        self.assertEqual((result["decision"], result["changed"], result["shape_changed"]), ("PILOT", 9, True))
        self.assertEqual(sorted(row[0] for row in result["roster"] if row[1]=="ENROLLED_TRANSITION"), expected)
        roles = {p: role for p, _, role in self.doc["rows"]}
        for path in expected:
            role = "MATERIAL" if path in dict(M.STANDALONE_ADDITIONS) else "OTHER_SELECTED"
            self.assertEqual(roles[path], role)
            change = self.classify(self.content_change(path))
            self.assertEqual((change["decision"], change["roster"]), ("PILOT", [[path, role]]))

    def test_exact_worker_transport_header_and_privacy_transition(self):
        old_doc, old_static = self.historical_v5()
        before = leaves_for(old_doc, old_static)
        doc, static = self.historical_v6()
        current = leaves_for(doc, static)
        header = M.H9B_HEADER_ADDITIONS[0]
        privacy = "docs/STORE_PRIVACY_READINESS.md"
        expected = sorted([header, privacy])
        self.assertEqual(doc["transition"]["added"], expected)
        self.assertEqual(doc["transition"]["before_shape_sha256"],
                         R.digest(R.shape_bytes(shape(before))))
        self.assertEqual(doc["transition"]["current_shape_sha256"],
                         R.digest(R.shape_bytes(shape(current))))
        for path in (self.policy_role, "LICENSING.md", "tools/ci/clang_fs_l0_material_enrollment.json"):
            changed_path(current, path)
        result = self.classify(current, before, doc, static_raw=encode(static))
        self.assertEqual((result["decision"], result["changed"], result["shape_changed"]), ("PILOT", 5, True))
        self.assertEqual(sorted(row[0] for row in result["roster"] if row[1]=="ENROLLED_TRANSITION"), expected)
        observed = {p: role for p, _, role in self.doc["rows"]}
        self.assertEqual(observed[header], "MATERIAL")
        self.assertEqual(observed[privacy], "DOC_ONLY")
        self.assertEqual(self.classify(self.content_change(header))["roster"], [[header, "MATERIAL"]])
        follow = self.classify(self.content_change(privacy))
        self.assertEqual((follow["decision"], follow["docs"], follow["selected"]), ("NOT_SELECTED", 1, 0))

    def test_exact_seed_export_push_route_transition(self):
        path = ".github/workflows/p0-fixed-carrier-seed-export-push.yml"
        old_doc, old_static = self.historical_v6()
        before = leaves_for(old_doc, old_static)
        doc, static = self.historical_c7()
        current = leaves_for(doc, static)
        self.assertEqual(doc["transition"]["added"], [path])
        self.assertEqual(doc["transition"]["before_shape_sha256"],
                         R.digest(R.shape_bytes(shape(before))))
        self.assertEqual(doc["transition"]["current_shape_sha256"],
                         R.digest(R.shape_bytes(shape(current))))
        for changed in (self.policy_role, "LICENSING.md"):
            changed_path(current, changed)
        result = self.classify(current, before, doc, static_raw=encode(static))
        self.assertEqual((result["decision"], result["changed"], result["shape_changed"]), ("PILOT", 3, True))
        self.assertEqual([row for row in result["roster"] if row[1]=="ENROLLED_TRANSITION"],
                         [[path, "ENROLLED_TRANSITION"]])
        self.assertEqual({p: role for p, _, role in self.doc["rows"]}[path], "OTHER_SELECTED")
        follow = self.classify(self.content_change(path))
        self.assertEqual((follow["decision"], follow["roster"]), ("PILOT", [[path, "OTHER_SELECTED"]]))

    def test_exact_aead_and_msix_route_transition(self):
        old_doc, old_static = self.historical_c7()
        before = leaves_for(old_doc, old_static)
        doc, static = self.historical_c8()
        current = leaves_for(doc, static)
        expected = sorted({path for path, _ in M.AEAD_STRUCTURAL_ADDITIONS} | {
            "tests/aead/README.md", "tools/store_manifest_eligibility.py",
            "tools/test_store_manifest_eligibility.py", "docs/STORE_MANIFEST_ELIGIBILITY.md",
        })
        self.assertEqual(doc["transition"]["added"], expected)
        self.assertEqual(doc["transition"]["before_shape_sha256"],
                         R.digest(R.shape_bytes(shape(before))))
        self.assertEqual(doc["transition"]["current_shape_sha256"],
                         R.digest(R.shape_bytes(shape(current))))
        for changed in (self.policy_role, "LICENSING.md", "tools/ci/clang_fs_l0_material_enrollment.json"):
            changed_path(current, changed)
        result = self.classify(current, before, doc, static_raw=encode(static))
        self.assertEqual((result["decision"], result["changed"], result["shape_changed"]), ("PILOT", 10, True))
        self.assertEqual(sorted(row[0] for row in result["roster"] if row[1]=="ENROLLED_TRANSITION"), expected)
        roles = {p: role for p, _, role in self.doc["rows"]}
        for path in expected:
            role = ("MATERIAL" if path in dict(M.AEAD_STRUCTURAL_ADDITIONS) else
                    "DOC_ONLY" if path == "docs/STORE_MANIFEST_ELIGIBILITY.md" else "OTHER_SELECTED")
            self.assertEqual(roles[path], role)
            change = self.classify(self.content_change(path))
            if role == "DOC_ONLY":
                self.assertEqual((change["decision"], change["docs"], change["selected"]), ("NOT_SELECTED", 1, 0))
            else:
                self.assertEqual((change["decision"], change["roster"]), ("PILOT", [[path, role]]))

    def test_exact_bridge_header_route_transition(self):
        path = M.BRIDGE_HEADER_ADDITIONS[0]
        old_doc, old_static = self.historical_c8()
        before = leaves_for(old_doc, old_static)
        doc, static = self.historical_c9()
        current = leaves_for(doc, static)
        self.assertEqual(doc["transition"]["added"], [path])
        self.assertEqual(doc["transition"]["before_shape_sha256"],
                         R.digest(R.shape_bytes(shape(before))))
        self.assertEqual(doc["transition"]["current_shape_sha256"],
                         R.digest(R.shape_bytes(shape(current))))
        for changed in (self.policy_role, "LICENSING.md", "tools/ci/clang_fs_l0_material_enrollment.json"):
            changed_path(current, changed)
        result = self.classify(current, before, doc, static_raw=encode(static))
        self.assertEqual((result["decision"], result["changed"], result["shape_changed"]), ("PILOT", 4, True))
        self.assertEqual([row for row in result["roster"] if row[1]=="ENROLLED_TRANSITION"],
                         [[path, "ENROLLED_TRANSITION"]])
        self.assertEqual({p: role for p, _, role in self.doc["rows"]}[path], "MATERIAL")
        follow = self.classify(self.content_change(path))
        self.assertEqual((follow["decision"], follow["roster"]), ("PILOT", [[path, "MATERIAL"]]))

    def test_exact_h10_stage_a_route_transition(self):
        old_doc, old_static = self.historical_c9()
        before = leaves_for(old_doc, old_static)
        expected = sorted({path for path, _ in M.H10_STAGE_A_ADDITIONS} | {
            ".github/workflows/p0-fixed-carrier-transfer-stage-a.yml",
            "tools/ci/qualify_hosted_transfer_stage_a.py",
        })
        doc, static = self.historical_c10()
        current = leaves_for(doc, static)
        self.assertEqual(doc["transition"]["added"], expected)
        self.assertEqual(doc["transition"]["before_shape_sha256"],
                         R.digest(R.shape_bytes(shape(before))))
        self.assertEqual(doc["transition"]["current_shape_sha256"],
                         R.digest(R.shape_bytes(shape(current))))
        for changed in (self.policy_role, "LICENSING.md", "tools/ci/clang_fs_l0_material_enrollment.json"):
            changed_path(current, changed)
        result = self.classify(current, before, doc, static_raw=encode(static))
        self.assertEqual((result["decision"], result["changed"], result["shape_changed"]), ("PILOT", 8, True))
        self.assertEqual(sorted(row[0] for row in result["roster"] if row[1]=="ENROLLED_TRANSITION"), expected)
        roles = {path: role for path, _, role in self.doc["rows"]}
        for path in expected:
            role = "MATERIAL" if path in dict(M.H10_STAGE_A_ADDITIONS) else "OTHER_SELECTED"
            self.assertEqual(roles[path], role)
            change = self.classify(self.content_change(path))
            self.assertEqual((change["decision"], change["roster"]), ("PILOT", [[path, role]]))

    def test_exact_p0_roadmap_docs_only_transition(self):
        path = "docs/P0_LOCAL_BRIDGE_ROADMAP.md"
        old_doc, old_static = self.historical_c10()
        before = leaves_for(old_doc, old_static)
        doc, static = self.historical_c11()
        current = leaves_for(doc, static)
        self.assertEqual(doc["transition"]["added"], [path])
        self.assertEqual(doc["transition"]["before_shape_sha256"],
                         R.digest(R.shape_bytes(shape(before))))
        self.assertEqual(doc["transition"]["current_shape_sha256"],
                         R.digest(R.shape_bytes(shape(current))))
        changed_path(current, self.policy_role)
        result = self.classify(current, before, doc, static_raw=encode(static))
        self.assertEqual((result["decision"], result["changed"], result["shape_changed"]), ("PILOT", 2, True))
        self.assertEqual([row for row in result["roster"] if row[1]=="ENROLLED_TRANSITION"],
                         [[path, "ENROLLED_TRANSITION"]])
        self.assertEqual({p: role for p, _, role in self.doc["rows"]}[path], "DOC_ONLY")
        follow = self.classify(self.content_change(path))
        self.assertEqual((follow["decision"], follow["docs"], follow["selected"]), ("NOT_SELECTED", 1, 0))

    def test_exact_h10_stage_b1_route_transition(self):
        old_doc, old_static = self.historical_c11()
        before = leaves_for(old_doc, old_static)
        expected = sorted({path for path, _ in M.H10_STAGE_B1_ADDITIONS} | {
            ".github/workflows/p0-fixed-carrier-output-transfer-stage-b1.yml",
            "tools/ci/qualify_hosted_output_transfer_stage_b1.py",
        })
        doc, static = self.historical_c12()
        current = leaves_for(doc, static)
        self.assertEqual(doc["transition"]["added"], expected)
        self.assertEqual(doc["transition"]["before_shape_sha256"],
                         R.digest(R.shape_bytes(shape(before))))
        self.assertEqual(doc["transition"]["current_shape_sha256"],
                         R.digest(R.shape_bytes(shape(current))))
        for changed in (self.policy_role, "LICENSING.md", "tools/ci/clang_fs_l0_material_enrollment.json"):
            changed_path(current, changed)
        result = self.classify(current, before, doc, static_raw=encode(static))
        self.assertEqual((result["decision"], result["changed"], result["shape_changed"]), ("PILOT", 9, True))
        self.assertEqual(sorted(row[0] for row in result["roster"] if row[1]=="ENROLLED_TRANSITION"), expected)
        roles = {path: role for path, _, role in self.doc["rows"]}
        for path in expected:
            role = "MATERIAL" if path in dict(M.H10_STAGE_B1_ADDITIONS) else "OTHER_SELECTED"
            self.assertEqual(roles[path], role)
            change = self.classify(self.content_change(path))
            self.assertEqual((change["decision"], change["roster"]), ("PILOT", [[path, role]]))
        for path in ("src/store_file.cpp", "src/windows/positioned_file_io.hpp"):
            change = self.classify(self.content_change(path))
            self.assertEqual((change["decision"], change["roster"]), ("PILOT", [[path, "MATERIAL"]]))

    def test_exact_h10_stage_b2_route_transition(self):
        old_doc, old_static = self.historical_c12()
        before = leaves_for(old_doc, old_static)
        expected = sorted({path for path, _ in M.H10_STAGE_B2_ADDITIONS} | {
            ".github/workflows/p0-h10-local-bridge-stage-b2-arm64.yml",
            ".github/workflows/p0-h10-local-bridge-stage-b2-x64.yml",
            "tools/ci/build_windows_h10_local_bridge_stage_b2.ps1",
            "tools/ci/p0_h10_local_bridge_stage_b2_arm64.ps1",
            "tools/ci/p0_h10_local_bridge_stage_b2_x64.ps1",
            "tools/ci/prepare_hosted_h10_b2_arm64_cmake.py",
        })
        doc, static = self.historical_c13()
        current = leaves_for(doc, static)
        self.assertEqual(doc["transition"]["added"], expected)
        self.assertEqual(doc["transition"]["before_shape_sha256"],
                         R.digest(R.shape_bytes(shape(before))))
        self.assertEqual(doc["transition"]["current_shape_sha256"],
                         R.digest(R.shape_bytes(shape(current))))
        for changed in (self.policy_role, "LICENSING.md", "tools/ci/clang_fs_l0_material_enrollment.json"):
            changed_path(current, changed)
        result = self.classify(current, before, doc, static_raw=encode(static))
        self.assertEqual((result["decision"], result["changed"], result["shape_changed"]), ("PILOT", 15, True))
        self.assertEqual(sorted(row[0] for row in result["roster"] if row[1]=="ENROLLED_TRANSITION"), expected)
        roles = {path: role for path, _, role in self.doc["rows"]}
        for path in expected:
            role = "MATERIAL" if path in dict(M.H10_STAGE_B2_ADDITIONS) else "OTHER_SELECTED"
            self.assertEqual(roles[path], role)
            change = self.classify(self.content_change(path))
            self.assertEqual((change["decision"], change["roster"]), ("PILOT", [[path, role]]))
        for path in ("src/store_file.cpp", "src/windows/fixed_carrier_output_transfer.hpp"):
            change = self.classify(self.content_change(path))
            self.assertEqual((change["decision"], change["roster"]), ("PILOT", [[path, "MATERIAL"]]))

    def test_exact_h10_stage_c1_route_transition(self):
        old_doc, old_static = self.historical_c13()
        before = leaves_for(old_doc, old_static)
        expected = sorted({path for path, _ in M.H10_STAGE_C1_ADDITIONS} | {
            ".github/workflows/p0-h10-local-bridge-stage-c1-arm64.yml",
            ".github/workflows/p0-h10-local-bridge-stage-c1-x64.yml",
            "tools/ci/build_windows_h10_local_bridge_stage_c1.ps1",
            "tools/ci/p0_h10_local_bridge_stage_c1_arm64.ps1",
            "tools/ci/p0_h10_local_bridge_stage_c1_x64.ps1",
            "tools/ci/prepare_hosted_h10_c1_arm64_cmake.py",
        })
        doc, static = self.historical_c14()
        current = leaves_for(doc, static)
        self.assertEqual(doc["transition"]["added"], expected)
        self.assertEqual(doc["transition"]["before_shape_sha256"],
                         R.digest(R.shape_bytes(shape(before))))
        self.assertEqual(doc["transition"]["current_shape_sha256"],
                         R.digest(R.shape_bytes(shape(current))))
        for changed in (self.policy_role, "LICENSING.md", "tools/ci/clang_fs_l0_material_enrollment.json"):
            changed_path(current, changed)
        result = self.classify(current, before, doc, static_raw=encode(static))
        self.assertEqual((result["decision"], result["changed"], result["shape_changed"]), ("PILOT", 13, True))
        self.assertEqual(sorted(row[0] for row in result["roster"] if row[1]=="ENROLLED_TRANSITION"), expected)
        roles = {path: role for path, _, role in self.doc["rows"]}
        for path in expected:
            role = "MATERIAL" if path in dict(M.H10_STAGE_C1_ADDITIONS) else "OTHER_SELECTED"
            self.assertEqual(roles[path], role)
            change = self.classify(self.content_change(path))
            self.assertEqual((change["decision"], change["roster"]), ("PILOT", [[path, role]]))
        for path in ("tests/h10_transfer_stage_b2_fixture.cpp", "tests/h10_transfer_stage_b2_transport.hpp"):
            change = self.classify(self.content_change(path))
            self.assertEqual((change["decision"], change["roster"]), ("PILOT", [[path, "MATERIAL"]]))

    def test_exact_h10_stage_c2_route_transition(self):
        old_doc, old_static = self.historical_c14()
        before = leaves_for(old_doc, old_static)
        expected = sorted({path for path, _ in M.H10_STAGE_C2_ADDITIONS} | {
            ".github/workflows/p0-h10-local-bridge-stage-c2-arm64.yml",
            ".github/workflows/p0-h10-local-bridge-stage-c2-x64.yml",
            "tools/ci/build_windows_h10_local_bridge_stage_c2.ps1",
            "tools/ci/p0_h10_local_bridge_stage_c2_arm64.ps1",
            "tools/ci/p0_h10_local_bridge_stage_c2_x64.ps1",
            "tools/ci/prepare_hosted_h10_c2_arm64_cmake.py",
        })
        doc, static = self.historical_c15()
        current = leaves_for(doc, static)
        self.assertEqual(doc["transition"]["added"], expected)
        self.assertEqual(doc["transition"]["before_shape_sha256"],
                         R.digest(R.shape_bytes(shape(before))))
        self.assertEqual(doc["transition"]["current_shape_sha256"],
                         R.digest(R.shape_bytes(shape(current))))
        for changed in (self.policy_role, "LICENSING.md", "tools/ci/clang_fs_l0_material_enrollment.json"):
            changed_path(current, changed)
        result = self.classify(current, before, doc, static_raw=encode(static))
        self.assertEqual((result["decision"], result["changed"], result["shape_changed"]), ("PILOT", 10, True))
        self.assertEqual(sorted(row[0] for row in result["roster"] if row[1]=="ENROLLED_TRANSITION"), expected)
        roles = {path: role for path, _, role in self.doc["rows"]}
        for path in expected:
            role = "MATERIAL" if path in dict(M.H10_STAGE_C2_ADDITIONS) else "OTHER_SELECTED"
            self.assertEqual(roles[path], role)
            change = self.classify(self.content_change(path))
            self.assertEqual((change["decision"], change["roster"]), ("PILOT", [[path, role]]))
        for path in ("src/windows/volume_app.cpp", "tests/h10_transfer_stage_b2_fixture.cpp",
                     "tests/h10_transfer_stage_b2_transport.hpp"):
            change = self.classify(self.content_change(path))
            self.assertEqual((change["decision"], change["roster"]), ("PILOT", [[path, "MATERIAL"]]))

    def test_exact_h10_stage_c3_route_transition(self):
        doc, static = self.historical_c16()
        base = leaves_for(doc, static)
        old_doc, old_static = self.historical_c15()
        before = leaves_for(old_doc, old_static)
        expected = sorted({path for path, _ in M.H10_STAGE_C3_ADDITIONS} | {
            ".github/workflows/p0-h10-local-bridge-stage-c3-arm64.yml",
            ".github/workflows/p0-h10-local-bridge-stage-c3-x64.yml",
            "tools/ci/build_windows_h10_local_bridge_stage_c3.ps1",
            "tools/ci/p0_h10_local_bridge_stage_c3_arm64.ps1",
            "tools/ci/p0_h10_local_bridge_stage_c3_x64.ps1",
            "tools/ci/prepare_hosted_h10_c3_arm64_cmake.py",
        })
        self.assertEqual(doc["transition"]["added"], expected)
        self.assertEqual(doc["transition"]["before_shape_sha256"],
                         R.digest(R.shape_bytes(shape(before))))
        self.assertEqual(doc["transition"]["current_shape_sha256"],
                         R.digest(R.shape_bytes(shape(base))))
        current = dict(base)
        for path in (self.policy_role, "LICENSING.md", "tools/ci/clang_fs_l0_material_enrollment.json"):
            changed_path(current, path)
        result = self.classify(current, before, doc, static_raw=encode(static))
        self.assertEqual((result["decision"], result["changed"], result["shape_changed"]), ("PILOT", 10, True))
        self.assertEqual(sorted(row[0] for row in result["roster"] if row[1]=="ENROLLED_TRANSITION"), expected)
        roles = {path: role for path, _, role in doc["rows"]}
        for path in expected:
            role = "MATERIAL" if path in dict(M.H10_STAGE_C3_ADDITIONS) else "OTHER_SELECTED"
            self.assertEqual(roles[path], role)
            change = self.classify(self.content_change(path))
            self.assertEqual((change["decision"], change["roster"]), ("PILOT", [[path, role]]))
        for path in ("src/store_file.cpp", "src/windows/fixed_carrier_output_transfer.hpp",
                     "src/windows/fixed_carrier_bridge.hpp", "tests/h10_transfer_stage_b2_backing.hpp",
                     "tests/h10_transfer_stage_b2_fixture.cpp", "tests/h10_transfer_stage_b2_transport.hpp"):
            change = self.classify(self.content_change(path))
            self.assertEqual((change["decision"], change["roster"]), ("PILOT", [[path, "MATERIAL"]]))

    def test_exact_h10_stage_c4b_route_transition(self):
        doc, static = self.historical_c17()
        base = leaves_for(doc, static)
        old_doc, old_static = self.historical_c16()
        before = leaves_for(old_doc, old_static)
        expected = sorted({path for path, _ in M.H10_STAGE_C4B_ADDITIONS} | {
            ".github/workflows/p0-fixed-carrier-durable-receipt-stage-c4b.yml",
            "tools/ci/qualify_hosted_durable_receipt_stage_c4b.py",
        })
        self.assertEqual(doc["transition"]["added"], expected)
        self.assertEqual(doc["transition"]["before_shape_sha256"],
                         R.digest(R.shape_bytes(shape(before))))
        self.assertEqual(doc["transition"]["current_shape_sha256"],
                         R.digest(R.shape_bytes(shape(base))))
        current = dict(base)
        for path in (self.policy_role, "LICENSING.md", "tools/ci/clang_fs_l0_material_enrollment.json"):
            changed_path(current, path)
        result = self.classify(current, before, doc, static_raw=encode(static))
        self.assertEqual((result["decision"], result["changed"], result["shape_changed"]), ("PILOT", 11, True))
        self.assertEqual(sorted(row[0] for row in result["roster"] if row[1]=="ENROLLED_TRANSITION"), expected)
        roles = {path: role for path, _, role in doc["rows"]}
        for path in expected:
            role = "MATERIAL" if path in dict(M.H10_STAGE_C4B_ADDITIONS) else "OTHER_SELECTED"
            self.assertEqual(roles[path], role)
            change = self.classify(self.content_change(path))
            self.assertEqual((change["decision"], change["roster"]), ("PILOT", [[path, role]]))

    def test_exact_complete_dashboard_gate_pair_transition(self):
        doc, static = self.historical_dashboard()
        base = leaves_for(doc, static)
        before_doc, before_static = self.historical_c17()
        before = leaves_for(before_doc, before_static)
        expected = list(R.DASHBOARD_GATE_INPUTS)
        self.assertEqual(doc["transition"]["added"], expected)
        self.assertEqual(doc["transition"]["before_shape_sha256"],
                         R.digest(R.shape_bytes(shape(before))))
        self.assertEqual(doc["transition"]["current_shape_sha256"],
                         R.digest(R.shape_bytes(shape(base))))
        current = dict(base)
        changed_path(current, self.policy_role)
        result = self.classify(current, before, doc, static_raw=encode(static))
        self.assertEqual((result["decision"], result["changed"], result["shape_changed"]), ("PILOT", 3, True))
        self.assertEqual([row[0] for row in result["roster"] if row[1]=="ENROLLED_TRANSITION"], expected)
        roles = {path: role for path, _, role in doc["rows"]}
        for path in expected:
            self.assertEqual(roles[path], "GATE_INPUT")
            change = self.classify(self.content_change(path))
            self.assertEqual((change["decision"], change["roster"]), ("PILOT", [[path, "GATE_INPUT"]]))
        current = dict(base)
        del current[expected[0]]
        bad = copy.deepcopy(doc)
        bad["rows"] = [row for row in bad["rows"] if row[0] != expected[0]]
        bad["transition"] = {
            "before_shape_sha256": R.digest(R.shape_bytes(shape(base))),
            "current_shape_sha256": R.digest(R.shape_bytes(shape(current))),
            "added": [], "removed": [expected[0]], "mode_changes": [],
        }
        changed_path(current, self.policy_role)
        self.rejected("route-policy", lambda: self.classify(current, base, bad, static_raw=encode(static)))
        for path in expected:
            bad = copy.deepcopy(doc)
            next(row for row in bad["rows"] if row[0] == path)[2] = "OTHER_SELECTED"
            changed = dict(base)
            changed_path(changed, self.policy_role)
            self.rejected("route-policy", lambda: self.classify(changed, base, bad, static_raw=encode(static)))

    def test_exact_h10_stage_c4c_route_transition(self):
        old_doc, old_static = self.historical_dashboard()
        before = leaves_for(old_doc, old_static)
        expected = sorted({path for path, _ in M.H10_STAGE_C4C_ADDITIONS} | {
            ".github/workflows/p0-h10-local-bridge-stage-c4c-arm64.yml",
            ".github/workflows/p0-h10-local-bridge-stage-c4c-x64.yml",
            "tools/ci/build_windows_h10_local_bridge_stage_c4c.ps1",
            "tools/ci/p0_h10_local_bridge_stage_c4c_arm64.ps1",
            "tools/ci/p0_h10_local_bridge_stage_c4c_x64.ps1",
            "tools/ci/prepare_hosted_h10_c4c_arm64_cmake.py",
        })
        doc, static = self.historical_c18()
        base = leaves_for(doc, static)
        self.assertEqual(doc["transition"]["added"], expected)
        self.assertEqual(doc["transition"]["before_shape_sha256"],
                         R.digest(R.shape_bytes(shape(before))))
        self.assertEqual(doc["transition"]["current_shape_sha256"],
                         R.digest(R.shape_bytes(shape(base))))
        current = dict(base)
        for path in (self.policy_role, "LICENSING.md", "tools/ci/clang_fs_l0_material_enrollment.json"):
            changed_path(current, path)
        result = self.classify(current, before, doc, static_raw=encode(static))
        self.assertEqual((result["decision"], result["changed"], result["shape_changed"]), ("PILOT", 18, True))
        self.assertEqual(sorted(row[0] for row in result["roster"] if row[1]=="ENROLLED_TRANSITION"), expected)
        roles = {path: role for path, _, role in doc["rows"]}
        for path in expected:
            role = "MATERIAL" if path in dict(M.H10_STAGE_C4C_ADDITIONS) else "OTHER_SELECTED"
            self.assertEqual(roles[path], role)
            changed = dict(base)
            changed_path(changed, path)
            change = self.classify(changed, base, doc, static_raw=encode(static))
            self.assertEqual((change["decision"], change["roster"]), ("PILOT", [[path, role]]))

    def test_exact_h10_stage_c4d_route_transition(self):
        old_doc, old_static = self.historical_c18()
        before = leaves_for(old_doc, old_static)
        doc, static = self.historical_c19()
        base = leaves_for(doc, static)
        expected = sorted({path for path, _ in M.H10_STAGE_C4D_ADDITIONS} | {
            ".github/workflows/p0-fixed-carrier-durable-receipt-stage-c4d.yml",
            "tools/ci/qualify_hosted_protected_witness_stage_c4d.py",
        })
        self.assertEqual(doc["transition"]["added"], expected)
        self.assertEqual(doc["transition"]["before_shape_sha256"],
                         R.digest(R.shape_bytes(shape(before))))
        self.assertEqual(doc["transition"]["current_shape_sha256"],
                         R.digest(R.shape_bytes(shape(base))))
        current = dict(base)
        for path in (self.policy_role, "LICENSING.md", "tools/ci/clang_fs_l0_material_enrollment.json"):
            changed_path(current, path)
        result = self.classify(current, before, doc, static_raw=encode(static))
        self.assertEqual((result["decision"], result["changed"], result["shape_changed"]), ("PILOT", 12, True))
        self.assertEqual(sorted(row[0] for row in result["roster"] if row[1]=="ENROLLED_TRANSITION"), expected)
        roles = {path: role for path, _, role in doc["rows"]}
        for path in expected:
            role = "MATERIAL" if path in dict(M.H10_STAGE_C4D_ADDITIONS) else "OTHER_SELECTED"
            self.assertEqual(roles[path], role)
            changed = dict(base)
            changed_path(changed, path)
            change = self.classify(changed, base, doc, static_raw=encode(static))
            self.assertEqual((change["decision"], change["roster"]), ("PILOT", [[path, role]]))

    def test_exact_h10_stage_c4e_a1_route_transition(self):
        prior_doc, prior_static = self.historical_c19()
        before = leaves_for(prior_doc, prior_static)
        doc, static = self.historical_c20()
        base = leaves_for(doc, static)
        expected = sorted(path for path, _ in M.H10_STAGE_C4E_A1_ADDITIONS)
        self.assertEqual(doc["transition"]["added"], expected)
        self.assertEqual(doc["transition"]["before_shape_sha256"],
                         R.digest(R.shape_bytes(shape(before))))
        self.assertEqual(doc["transition"]["current_shape_sha256"],
                         R.digest(R.shape_bytes(shape(base))))
        current = dict(base)
        for path in (self.policy_role, "LICENSING.md", "tools/ci/clang_fs_l0_material_enrollment.json"):
            changed_path(current, path)
        result = self.classify(current, before, doc, static_raw=encode(static))
        self.assertEqual((result["decision"], result["changed"], result["shape_changed"]), ("PILOT", 5, True))
        self.assertEqual(sorted(row[0] for row in result["roster"] if row[1]=="ENROLLED_TRANSITION"), expected)
        roles = {path: role for path, _, role in doc["rows"]}
        for path in expected:
            self.assertEqual(roles[path], "MATERIAL")
            changed = dict(base)
            changed_path(changed, path)
            change = self.classify(changed, base, doc, static_raw=encode(static))
            self.assertEqual((change["decision"], change["roster"]), ("PILOT", [[path, "MATERIAL"]]))

    def test_exact_h10_stage_c4e_b1_route_transition(self):
        doc, static = self.historical_c21()
        base = leaves_for(doc, static)
        prior_doc, prior_static = self.historical_c20()
        before = leaves_for(prior_doc, prior_static)
        expected = sorted({path for path, _ in M.H10_STAGE_C4E_B1_ADDITIONS} | {
            ".github/workflows/p0-fixed-carrier-independent-anchor-stage-c4e.yml",
            "tools/ci/qualify_hosted_independent_anchor_stage_c4e.py",
        })
        self.assertEqual(doc["transition"]["added"], expected)
        self.assertEqual(doc["transition"]["before_shape_sha256"],
                         R.digest(R.shape_bytes(shape(before))))
        self.assertEqual(doc["transition"]["current_shape_sha256"],
                         R.digest(R.shape_bytes(shape(base))))
        current = dict(base)
        for path in (self.policy_role, "LICENSING.md", "tools/ci/clang_fs_l0_material_enrollment.json"):
            changed_path(current, path)
        result = self.classify(current, before, doc, static_raw=encode(static))
        self.assertEqual((result["decision"], result["changed"], result["shape_changed"]), ("PILOT", 10, True))
        self.assertEqual(sorted(row[0] for row in result["roster"] if row[1]=="ENROLLED_TRANSITION"), expected)
        roles = {path: role for path, _, role in doc["rows"]}
        for path in expected:
            role = "MATERIAL" if path in dict(M.H10_STAGE_C4E_B1_ADDITIONS) else "OTHER_SELECTED"
            self.assertEqual(roles[path], role)
            changed = dict(base)
            changed_path(changed, path)
            change = self.classify(changed, base, doc, static_raw=encode(static))
            self.assertEqual((change["decision"], change["roster"]), ("PILOT", [[path, role]]))

    def test_exact_common_security_shadow_route_transition(self):
        prior_doc, prior_static = self.historical_c21()
        before = leaves_for(prior_doc, prior_static)
        common_doc, common_static = self.historical_common_r1c()
        base = leaves_for(common_doc, common_static)
        expected = [
            "tools/ci/flitz_security_route.py",
            "tools/ci/test_flitz_security_route.py",
        ]
        self.assertEqual(common_doc["transition"]["added"], expected)
        self.assertEqual(common_doc["transition"]["before_shape_sha256"], "e985f38b49f1247a192e4040669b8d7667a4b5cc1f7e0bfa83f71bbedda46475")
        self.assertEqual(common_doc["transition"]["current_shape_sha256"], "749723f1c6d6dbb3cf2376c7d0300ef0baf4186d3fbcab93acf4034c0850447f")
        self.assertEqual(R.digest(R.shape_bytes(shape(before))), common_doc["transition"]["before_shape_sha256"])
        self.assertEqual(R.digest(R.shape_bytes(shape(base))), common_doc["transition"]["current_shape_sha256"])
        current = dict(base)
        for path in (self.policy_role, "LICENSING.md"):
            changed_path(current, path)
        result = self.classify(current, before, common_doc, static_raw=encode(common_static))
        self.assertEqual((result["decision"], result["changed"], result["shape_changed"]), ("PILOT", 4, True))
        self.assertEqual(sorted(row[0] for row in result["roster"] if row[1]=="ENROLLED_TRANSITION"), expected)
        roles = {path: role for path, _, role in common_doc["rows"]}
        for path in expected:
            self.assertEqual(roles[path], "OTHER_SELECTED")
            changed = dict(base)
            changed_path(changed, path)
            change = self.classify(changed, base, common_doc, static_raw=encode(common_static))
            self.assertEqual((change["decision"], change["roster"]), ("PILOT", [[path, "OTHER_SELECTED"]]))
            incomplete = dict(current)
            del incomplete[path]
            self.rejected("route-shape", lambda: self.classify(incomplete, before, common_doc, static_raw=encode(common_static)))

    def test_exact_common_native_event_and_private_msix_route_transition(self):
        prior_doc, prior_static = self.historical_common_r1c()
        before = leaves_for(prior_doc, prior_static)
        doc, static = self.historical_common_event_msix()
        base = leaves_for(doc, static)
        expected = [
            "tools/ci/flitz_security_event_route.py",
            "tools/ci/test_flitz_security_event_route.py",
            "tools/flitzfs_private_msix_fixture.py",
            "tools/test_flitzfs_private_msix_fixture.py",
        ]
        self.assertEqual(doc["transition"]["added"], expected)
        self.assertEqual(doc["transition"]["before_shape_sha256"], "749723f1c6d6dbb3cf2376c7d0300ef0baf4186d3fbcab93acf4034c0850447f")
        self.assertEqual(doc["transition"]["current_shape_sha256"], "1cf25d616c587dc7c4d4345099429972ecdce08a9832b35ee883ecc36fe40056")
        self.assertEqual(R.digest(R.shape_bytes(shape(before))), doc["transition"]["before_shape_sha256"])
        self.assertEqual(R.digest(R.shape_bytes(shape(base))), doc["transition"]["current_shape_sha256"])
        current = dict(base)
        for path in (self.policy_role, "LICENSING.md"):
            changed_path(current, path)
        result = self.classify(current, before, doc, static_raw=encode(static))
        self.assertEqual((result["decision"], result["changed"], result["shape_changed"]), ("PILOT", 6, True))
        self.assertEqual(sorted(row[0] for row in result["roster"] if row[1]=="ENROLLED_TRANSITION"), expected)
        roles = {path: role for path, _, role in doc["rows"]}
        for path in expected:
            self.assertEqual(roles[path], "OTHER_SELECTED")
            changed = dict(base)
            changed_path(changed, path)
            change = self.classify(changed, base, doc, static_raw=encode(static))
            self.assertEqual((change["decision"], change["roster"]), ("PILOT", [[path, "OTHER_SELECTED"]]))
            incomplete = dict(current)
            del incomplete[path]
            self.rejected("route-shape", lambda: self.classify(incomplete, before, doc, static_raw=encode(static)))

    def test_exact_common_native_current_receipt_route_transition(self):
        prior_doc, prior_static = self.historical_common_event_msix()
        before = leaves_for(prior_doc, prior_static)
        doc, static = self.historical_common_current_receipt()
        base = leaves_for(doc, static)
        expected = [
            "tools/ci/flitz_security_current_receipt.py",
            "tools/ci/test_flitz_security_current_receipt.py",
        ]
        self.assertEqual(doc["transition"]["added"], expected)
        self.assertEqual(doc["transition"]["before_shape_sha256"], "1cf25d616c587dc7c4d4345099429972ecdce08a9832b35ee883ecc36fe40056")
        self.assertEqual(doc["transition"]["current_shape_sha256"], "e10482a443146fe6410ccb17cac130847ff5a3246164933e2c9a08a9bd91f9be")
        self.assertEqual(R.digest(R.shape_bytes(shape(before))), doc["transition"]["before_shape_sha256"])
        self.assertEqual(R.digest(R.shape_bytes(shape(base))), doc["transition"]["current_shape_sha256"])
        current = dict(base)
        for path in (self.policy_role, "LICENSING.md"):
            changed_path(current, path)
        result = self.classify(current, before, doc, static_raw=encode(static))
        self.assertEqual((result["decision"], result["changed"], result["shape_changed"]), ("PILOT", 4, True))
        self.assertEqual(sorted(row[0] for row in result["roster"] if row[1]=="ENROLLED_TRANSITION"), expected)
        roles = {path: role for path, _, role in doc["rows"]}
        for path in expected:
            self.assertEqual(roles[path], "OTHER_SELECTED")
            changed = dict(base)
            changed_path(changed, path)
            change = self.classify(changed, base, doc, static_raw=encode(static))
            self.assertEqual((change["decision"], change["roster"]), ("PILOT", [[path, "OTHER_SELECTED"]]))
            incomplete = dict(current)
            del incomplete[path]
            self.rejected("route-shape", lambda: self.classify(incomplete, before, doc, static_raw=encode(static)))

    def test_exact_common_store_and_configured_graph_route_transition(self):
        prior_doc, prior_static = self.historical_common_current_receipt()
        before = leaves_for(prior_doc, prior_static)
        doc, static = self.historical_common_store_graph()
        base = leaves_for(doc, static)
        expected = [
            "tools/ci/flitz_configured_route_adapter.py",
            "tools/ci/flitz_private_store_evidence.py",
            "tools/ci/flitz_store_audit_contract.py",
            "tools/ci/flitz_store_audit_matrix.json",
            "tools/ci/flitz_store_audit_policy.py",
            "tools/ci/flitz_store_audit_security.py",
            "tools/ci/test_flitz_configured_route_adapter.py",
            "tools/ci/test_flitz_private_store_evidence.py",
            "tools/ci/test_flitz_store_audit_policy.py",
            "tools/ci/test_flitz_store_audit_security.py",
        ]
        self.assertEqual(doc["transition"]["added"], expected)
        self.assertEqual(doc["transition"]["before_shape_sha256"], "e10482a443146fe6410ccb17cac130847ff5a3246164933e2c9a08a9bd91f9be")
        self.assertEqual(doc["transition"]["current_shape_sha256"], "8ba31e6f4693cef282c185ffe400235a15191f0212c7931b2cc7389e3ce56a76")
        self.assertEqual(R.digest(R.shape_bytes(shape(before))), doc["transition"]["before_shape_sha256"])
        self.assertEqual(R.digest(R.shape_bytes(shape(base))), doc["transition"]["current_shape_sha256"])
        current = dict(base)
        for path in (self.policy_role, "LICENSING.md"):
            changed_path(current, path)
        result = self.classify(current, before, doc, static_raw=encode(static))
        self.assertEqual((result["decision"], result["changed"], result["shape_changed"]), ("PILOT", 12, True))
        self.assertEqual(sorted(row[0] for row in result["roster"] if row[1]=="ENROLLED_TRANSITION"), expected)
        roles = {path: role for path, _, role in doc["rows"]}
        for path in expected:
            self.assertEqual(roles[path], "OTHER_SELECTED")
            changed = dict(base)
            changed_path(changed, path)
            change = self.classify(changed, base, doc, static_raw=encode(static))
            self.assertEqual((change["decision"], change["roster"]), ("PILOT", [[path, "OTHER_SELECTED"]]))
            incomplete = dict(current)
            del incomplete[path]
            self.rejected("route-shape", lambda: self.classify(incomplete, before, doc, static_raw=encode(static)))

    def test_exact_common_store_preflight_and_held_source_route_transition(self):
        prior_doc, prior_static = self.historical_common_store_graph()
        before = leaves_for(prior_doc, prior_static)
        doc, static = self.historical_common_store_preflight()
        base = leaves_for(doc, static)
        expected = [
            ".github/workflows/flitz-store-preflight.yml",
            "tools/ci/flitz_security_current_held.py",
            "tools/ci/flitz_security_current_held_bootstrap.py",
            "tools/ci/flitz_store_preflight.py",
            "tools/ci/flitz_store_preflight_hosted.py",
            "tools/ci/flitz_store_preflight_native_route.py",
            "tools/ci/test_flitz_security_current_held.py",
            "tools/ci/test_flitz_store_preflight.py",
            "tools/ci/test_flitz_store_preflight_hosted.py",
            "tools/ci/test_flitz_store_preflight_native_route.py",
        ]
        existing = ".github/workflows/flitz-security-coverage-receipt.yml"
        self.assertEqual(doc["transition"]["added"], expected)
        self.assertEqual(doc["transition"]["before_shape_sha256"], "8ba31e6f4693cef282c185ffe400235a15191f0212c7931b2cc7389e3ce56a76")
        self.assertEqual(doc["transition"]["current_shape_sha256"], "d6d5322d4df0eb2646705559f4299e52e37a695dbf8ffeca948f62b8aa155f2f")
        self.assertEqual(R.digest(R.shape_bytes(shape(before))), doc["transition"]["before_shape_sha256"])
        self.assertEqual(R.digest(R.shape_bytes(shape(base))), doc["transition"]["current_shape_sha256"])
        current = dict(base)
        for path in (self.policy_role, "LICENSING.md", existing):
            changed_path(current, path)
        result = self.classify(current, before, doc, static_raw=encode(static))
        self.assertEqual((result["decision"], result["changed"], result["shape_changed"]), ("PILOT", 13, True))
        self.assertEqual(sorted(row[0] for row in result["roster"] if row[1]=="ENROLLED_TRANSITION"), expected)
        roles = {path: role for path, _, role in doc["rows"]}
        self.assertEqual(roles[existing], "OTHER_SELECTED")
        self.assertIn([existing, "OTHER_SELECTED"], result["roster"])
        for path in expected:
            self.assertEqual(roles[path], "OTHER_SELECTED")
            changed = dict(base)
            changed_path(changed, path)
            change = self.classify(changed, base, doc, static_raw=encode(static))
            self.assertEqual((change["decision"], change["roster"]), ("PILOT", [[path, "OTHER_SELECTED"]]))
            incomplete = dict(current)
            del incomplete[path]
            self.rejected("route-shape", lambda: self.classify(incomplete, before, doc, static_raw=encode(static)))

    def test_exact_private_msix_stock_metadata_route_transition(self):
        prior_doc, prior_static = self.historical_common_store_preflight()
        before = leaves_for(prior_doc, prior_static)
        doc, static = self.historical_private_msix_stock()
        base = leaves_for(doc, static)
        expected = ".github/workflows/private-msix-stock-x64-metadata.yml"
        self.assertEqual(doc["transition"]["added"], [expected])
        self.assertEqual(doc["transition"]["before_shape_sha256"], "d6d5322d4df0eb2646705559f4299e52e37a695dbf8ffeca948f62b8aa155f2f")
        self.assertEqual(doc["transition"]["current_shape_sha256"], "c2848ed76c66bbf0c33f7982a344d17c8b2500780769a510675a24d4943055e5")
        self.assertEqual(R.digest(R.shape_bytes(shape(before))), doc["transition"]["before_shape_sha256"])
        self.assertEqual(R.digest(R.shape_bytes(shape(base))), doc["transition"]["current_shape_sha256"])
        current = dict(base)
        for path in (self.policy_role, "LICENSING.md"):
            changed_path(current, path)
        result = self.classify(current, before, doc, static_raw=encode(static))
        self.assertEqual((result["decision"], result["changed"], result["shape_changed"]), ("PILOT", 3, True))
        self.assertEqual(sorted(row[0] for row in result["roster"] if row[1]=="ENROLLED_TRANSITION"), [expected])
        roles = {path: role for path, _, role in doc["rows"]}
        self.assertEqual(roles[expected], "OTHER_SELECTED")
        changed = dict(base)
        changed_path(changed, expected)
        change = self.classify(changed, base, doc, static_raw=encode(static))
        self.assertEqual((change["decision"], change["roster"]), ("PILOT", [[expected, "OTHER_SELECTED"]]))
        incomplete = dict(current)
        del incomplete[expected]
        self.rejected("route-shape", lambda: self.classify(incomplete, before, doc, static_raw=encode(static)))

    def test_exact_c4e_b2a_inert_stock_route_transition(self):
        prior_doc, prior_static = self.historical_private_msix_stock()
        before = leaves_for(prior_doc, prior_static)
        doc, static = self.historical_b2a_inert_stock()
        base = leaves_for(doc, static)
        expected = ".github/workflows/p0-fixed-carrier-preparation-stock-metadata-c4e-b2a.yml"
        self.assertEqual(doc["transition"]["added"], [expected])
        self.assertEqual(doc["transition"]["before_shape_sha256"], "c2848ed76c66bbf0c33f7982a344d17c8b2500780769a510675a24d4943055e5")
        self.assertEqual(doc["transition"]["current_shape_sha256"], "7343b8a220a8660c89ab2616473a037a5cfa48bc6cc0003d6fcbff684bf17916")
        self.assertEqual(R.digest(R.shape_bytes(shape(before))), doc["transition"]["before_shape_sha256"])
        self.assertEqual(R.digest(R.shape_bytes(shape(base))), doc["transition"]["current_shape_sha256"])
        current = dict(base)
        for path in (self.policy_role, "LICENSING.md"):
            changed_path(current, path)
        result = self.classify(current, before, doc, static_raw=encode(static))
        self.assertEqual((result["decision"], result["changed"], result["shape_changed"]), ("PILOT", 3, True))
        self.assertEqual(sorted(row[0] for row in result["roster"] if row[1]=="ENROLLED_TRANSITION"), [expected])
        roles = {path: role for path, _, role in doc["rows"]}
        self.assertEqual(roles[expected], "OTHER_SELECTED")
        changed = dict(base)
        changed_path(changed, expected)
        change = self.classify(changed, base, doc, static_raw=encode(static))
        self.assertEqual((change["decision"], change["roster"]), ("PILOT", [[expected, "OTHER_SELECTED"]]))
        incomplete = dict(current)
        del incomplete[expected]
        self.rejected("route-shape", lambda: self.classify(incomplete, before, doc, static_raw=encode(static)))

    def test_exact_common_store_ui_and_lint_route_transition(self):
        prior_doc, prior_static = self.historical_b2a_inert_stock()
        before = leaves_for(prior_doc, prior_static)
        doc, static = self.historical_common_ui105()
        base = leaves_for(doc, static)
        expected = [
            "tools/ci/flitz_store_ui_selector.py",
            "tools/ci/test_flitz_store_ui_selector.py",
        ]
        existing = [
            ".github/workflows/flitz-store-preflight.yml",
            ".github/workflows/flitz-workflow-lint.yml",
            "tools/ci/flitz_store_preflight.py",
            "tools/ci/flitz_store_preflight_hosted.py",
            "tools/ci/test_flitz_store_preflight.py",
            "tools/ci/test_flitz_store_preflight_hosted.py",
        ]
        self.assertEqual(doc["transition"]["added"], expected)
        self.assertEqual(doc["transition"]["before_shape_sha256"], "7343b8a220a8660c89ab2616473a037a5cfa48bc6cc0003d6fcbff684bf17916")
        self.assertEqual(doc["transition"]["current_shape_sha256"], "1c9c2ef79cb5a9f69162ff6cec2d28e25c62cc2e1df2511009ca0ffbc5bf4650")
        self.assertEqual(R.digest(R.shape_bytes(shape(before))), doc["transition"]["before_shape_sha256"])
        self.assertEqual(R.digest(R.shape_bytes(shape(base))), doc["transition"]["current_shape_sha256"])
        current = dict(base)
        for path in (self.policy_role, "LICENSING.md", *existing):
            changed_path(current, path)
        result = self.classify(current, before, doc, static_raw=encode(static))
        self.assertEqual((result["decision"], result["changed"], result["shape_changed"]), ("PILOT", 10, True))
        self.assertEqual(sorted(row[0] for row in result["roster"] if row[1]=="ENROLLED_TRANSITION"), expected)
        roles = {path: role for path, _, role in doc["rows"]}
        for path in existing:
            self.assertEqual(roles[path], "OTHER_SELECTED")
            self.assertIn([path, "OTHER_SELECTED"], result["roster"])
        for path in expected:
            self.assertEqual(roles[path], "OTHER_SELECTED")
            changed = dict(base)
            changed_path(changed, path)
            change = self.classify(changed, base, doc, static_raw=encode(static))
            self.assertEqual((change["decision"], change["roster"]), ("PILOT", [[path, "OTHER_SELECTED"]]))
            incomplete = dict(current)
            del incomplete[path]
            self.rejected("route-shape", lambda: self.classify(incomplete, before, doc, static_raw=encode(static)))

    def test_exact_common_m1_and_private_msix_structural_source_transition(self):
        prior_doc, prior_static = self.historical_common_ui105()
        before = leaves_for(prior_doc, prior_static)
        doc, static = self.historical_common_m1_msix()
        base = leaves_for(doc, static)
        expected = [
            "tools/ci/flitz_source_policy_v2.py",
            "tools/ci/test_flitz_source_policy_v2.py",
            "tools/flitzfs_private_msix_assets.py",
            "tools/flitzfs_private_msix_prepack.py",
            "tools/flitzfs_private_msix_readback.py",
            "tools/test_flitzfs_private_msix_prepack.py",
            "tools/test_flitzfs_private_msix_readback.py",
        ]
        self.assertEqual(doc["transition"]["added"], expected)
        self.assertEqual(doc["transition"]["before_shape_sha256"], "1c9c2ef79cb5a9f69162ff6cec2d28e25c62cc2e1df2511009ca0ffbc5bf4650")
        self.assertEqual(doc["transition"]["current_shape_sha256"], "e7a7cfa4f3b567fa46e38631347825dd49cdbf5cd24894d355f2681a036afae5")
        self.assertEqual(R.digest(R.shape_bytes(shape(before))), doc["transition"]["before_shape_sha256"])
        self.assertEqual(R.digest(R.shape_bytes(shape(base))), doc["transition"]["current_shape_sha256"])
        current = dict(base)
        for path in (self.policy_role, "LICENSING.md"):
            changed_path(current, path)
        result = self.classify(current, before, doc, static_raw=encode(static))
        self.assertEqual((result["decision"], result["changed"], result["shape_changed"]), ("PILOT", 9, True))
        self.assertEqual(sorted(row[0] for row in result["roster"] if row[1]=="ENROLLED_TRANSITION"), expected)
        roles = {path: role for path, _, role in doc["rows"]}
        for path in expected:
            self.assertEqual(roles[path], "OTHER_SELECTED")
            changed = dict(base)
            changed_path(changed, path)
            change = self.classify(changed, base, doc, static_raw=encode(static))
            self.assertEqual((change["decision"], change["roster"]), ("PILOT", [[path, "OTHER_SELECTED"]]))
            incomplete = dict(current)
            del incomplete[path]
            self.rejected("route-shape", lambda: self.classify(incomplete, before, doc, static_raw=encode(static)))

    def test_exact_b2a_managed_stock_and_lint_route_transition(self):
        prior_doc, prior_static = self.historical_common_m1_msix()
        before = leaves_for(prior_doc, prior_static)
        doc, static = self.historical_b2a_managed_stock()
        base = leaves_for(doc, static)
        path = ".github/workflows/p0-fixed-carrier-preparation-managed-stock-c4e-b2a.yml"
        lint = ".github/workflows/flitz-workflow-lint.yml"
        self.assertEqual(doc["transition"]["added"], [path])
        self.assertEqual(doc["transition"]["before_shape_sha256"], "e7a7cfa4f3b567fa46e38631347825dd49cdbf5cd24894d355f2681a036afae5")
        self.assertEqual(doc["transition"]["current_shape_sha256"], "3c7b782f012c317091550855e5c62154f0604fef4ad767dfad3b5ba2efdaff72")
        self.assertEqual(R.digest(R.shape_bytes(shape(before))), doc["transition"]["before_shape_sha256"])
        self.assertEqual(R.digest(R.shape_bytes(shape(base))), doc["transition"]["current_shape_sha256"])
        current = dict(base)
        for name in (self.policy_role, "LICENSING.md", lint):
            changed_path(current, name)
        result = self.classify(current, before, doc, static_raw=encode(static))
        self.assertEqual((result["decision"], result["changed"], result["shape_changed"]), ("PILOT", 4, True))
        self.assertEqual(sorted(row[0] for row in result["roster"] if row[1]=="ENROLLED_TRANSITION"), [path])
        roles = {name: role for name, _, role in doc["rows"]}
        for name in (path, lint):
            self.assertEqual(roles[name], "OTHER_SELECTED")
            changed = dict(base)
            changed_path(changed, name)
            change = self.classify(changed, base, doc, static_raw=encode(static))
            self.assertEqual((change["decision"], change["roster"]), ("PILOT", [[name, "OTHER_SELECTED"]]))
        self.assertIn([lint, "OTHER_SELECTED"], result["roster"])
        incomplete = dict(current)
        del incomplete[path]
        self.rejected("route-shape", lambda: self.classify(incomplete, before, doc, static_raw=encode(static)))

    def test_exact_b2a_roslyn_loaded_stock_route_transition(self):
        prior_doc, prior_static = self.historical_b2a_managed_stock()
        before = leaves_for(prior_doc, prior_static)
        path = ".github/workflows/p0-fixed-carrier-preparation-roslyn-diagnostics-c4e-b2a.yml"
        doc, static = self.historical_b2a_roslyn_loaded_stock()
        base = leaves_for(doc, static)
        self.assertEqual(doc["transition"]["added"], [path])
        self.assertEqual(doc["transition"]["before_shape_sha256"], "3c7b782f012c317091550855e5c62154f0604fef4ad767dfad3b5ba2efdaff72")
        self.assertEqual(doc["transition"]["current_shape_sha256"], "812fa49486a8d5e2c40822c46b4bdbd35d188fd28731b91b98b0edd1ffaa69fd")
        self.assertEqual(R.digest(R.shape_bytes(shape(before))), doc["transition"]["before_shape_sha256"])
        self.assertEqual(R.digest(R.shape_bytes(shape(base))), doc["transition"]["current_shape_sha256"])
        current = dict(base)
        changed_path(current, self.policy_role)
        changed_path(current, "LICENSING.md")
        result = self.classify(current, before, doc, static_raw=encode(static))
        self.assertEqual((result["decision"], result["changed"], result["shape_changed"]), ("PILOT", 3, True))
        self.assertEqual(sorted(row[0] for row in result["roster"] if row[1]=="ENROLLED_TRANSITION"), [path])
        roles = {name: role for name, _, role in doc["rows"]}
        self.assertEqual(roles[path], "OTHER_SELECTED")
        changed = dict(base)
        changed_path(changed, path)
        change = self.classify(changed, base, doc, static_raw=encode(static))
        self.assertEqual((change["decision"], change["roster"]), ("PILOT", [[path, "OTHER_SELECTED"]]))
        incomplete = dict(current)
        del incomplete[path]
        self.rejected("route-shape", lambda: self.classify(incomplete, before, doc, static_raw=encode(static)))

    def test_exact_common_license_provenance_route_transition(self):
        prior_doc, prior_static = self.historical_b2a_roslyn_loaded_stock()
        before = leaves_for(prior_doc, prior_static)
        paths = ["tools/ci/flitz_license_provenance.py", "tools/ci/test_flitz_license_provenance.py"]
        doc, static = self.historical_common_license_provenance()
        base = leaves_for(doc, static)
        self.assertEqual(doc["transition"]["added"], paths)
        self.assertEqual(doc["transition"]["before_shape_sha256"], "812fa49486a8d5e2c40822c46b4bdbd35d188fd28731b91b98b0edd1ffaa69fd")
        self.assertEqual(doc["transition"]["current_shape_sha256"], "21d1d4143820439e28a5f1af7ad8bca3bbce76c290e2ff2b378c42c46a16d176")
        self.assertEqual(R.digest(R.shape_bytes(shape(before))), doc["transition"]["before_shape_sha256"])
        self.assertEqual(R.digest(R.shape_bytes(shape(base))), doc["transition"]["current_shape_sha256"])
        current = dict(base)
        changed_path(current, self.policy_role)
        changed_path(current, "LICENSING.md")
        result = self.classify(current, before, doc, static_raw=encode(static))
        self.assertEqual((result["decision"], result["changed"], result["shape_changed"]), ("PILOT", 4, True))
        self.assertEqual(sorted(row[0] for row in result["roster"] if row[1]=="ENROLLED_TRANSITION"), paths)
        roles = {name: role for name, _, role in doc["rows"]}
        for path in paths:
            self.assertEqual(roles[path], "OTHER_SELECTED")
            changed = dict(base)
            changed_path(changed, path)
            change = self.classify(changed, base, doc, static_raw=encode(static))
            self.assertEqual((change["decision"], change["roster"]), ("PILOT", [[path, "OTHER_SELECTED"]]))
            incomplete = dict(current)
            del incomplete[path]
            self.rejected("route-shape", lambda: self.classify(incomplete, before, doc, static_raw=encode(static)))

    def test_exact_cfapi_local_compressed_read_route_transition(self):
        prior_doc, prior_static = self.historical_common_license_provenance()
        before = leaves_for(prior_doc, prior_static)
        path = ".github/workflows/p0-cfapi-local-compressed-read.yml"
        doc, static = self.historical_cfapi_local_compressed_read()
        base = leaves_for(doc, static)
        self.assertEqual(doc["transition"]["added"], [path])
        self.assertEqual(doc["transition"]["before_shape_sha256"], "21d1d4143820439e28a5f1af7ad8bca3bbce76c290e2ff2b378c42c46a16d176")
        self.assertEqual(doc["transition"]["current_shape_sha256"], "f0d388e6e9fb05866e5bef2b86f1f26ce626331b7d60953131f35abfa3c1b04d")
        self.assertEqual(R.digest(R.shape_bytes(shape(before))), doc["transition"]["before_shape_sha256"])
        self.assertEqual(R.digest(R.shape_bytes(shape(base))), doc["transition"]["current_shape_sha256"])
        current = dict(base)
        for changed in (self.policy_role, "LICENSING.md", "README.md"):
            changed_path(current, changed)
        result = self.classify(current, before, doc, static_raw=encode(static))
        self.assertEqual((result["decision"], result["changed"], result["shape_changed"]), ("PILOT", 4, True))
        self.assertEqual(result["docs"], 1)
        self.assertEqual(sorted(row[0] for row in result["roster"] if row[1]=="ENROLLED_TRANSITION"), [path])
        self.assertEqual({name: role for name, _, role in doc["rows"]}[path], "OTHER_SELECTED")
        changed = dict(base)
        changed_path(changed, path)
        change = self.classify(changed, base, doc, static_raw=encode(static))
        self.assertEqual((change["decision"], change["roster"]), ("PILOT", [[path, "OTHER_SELECTED"]]))
        incomplete = dict(current)
        del incomplete[path]
        self.rejected("route-shape", lambda: self.classify(incomplete, before, doc, static_raw=encode(static)))

    def test_exact_reduced_historical_reference_source_transition(self):
        prior_doc, prior_static = self.historical_cfapi_local_compressed_read()
        before = leaves_for(prior_doc, prior_static)
        doc, static = self.historical_stage_a()
        base = leaves_for(doc, static)
        paths = ["tools/ci/flitz_nested_source_consistency.py","tools/ci/flitz_source_historical_authority.json","tools/ci/flitz_store_local_msix_profile.py","tools/ci/test_flitz_nested_source_consistency.py","tools/ci/test_flitz_store_local_msix_profile.py"]
        self.assertEqual(doc["transition"]["added"], paths)
        self.assertEqual(doc["transition"]["before_shape_sha256"], "f0d388e6e9fb05866e5bef2b86f1f26ce626331b7d60953131f35abfa3c1b04d")
        self.assertEqual(doc["transition"]["current_shape_sha256"], "e6f0867a11710a27216c449971256bd0f2de0d07f12e616de8b522bde16fd2d1")
        self.assertEqual(R.digest(R.shape_bytes(shape(before))), doc["transition"]["before_shape_sha256"])
        self.assertEqual(R.digest(R.shape_bytes(shape(base))), doc["transition"]["current_shape_sha256"])
        current = dict(base)
        for path in (self.policy_role, "LICENSING.md"):
            changed_path(current, path)
        result = self.classify(current, before, doc, static_raw=encode(static))
        self.assertEqual((result["decision"], result["changed"], result["shape_changed"]), ("PILOT", 7, True))
        self.assertEqual(sorted(row[0] for row in result["roster"] if row[1]=="ENROLLED_TRANSITION"), paths)
        roles = {name: role for name, _, role in self.doc["rows"]}
        for path in paths:
            self.assertEqual(roles[path], "OTHER_SELECTED")
            self.assertEqual(self.classify(self.content_change(path))["roster"], [[path, "OTHER_SELECTED"]])
            incomplete = dict(current)
            del incomplete[path]
            self.rejected("route-shape", lambda: self.classify(incomplete, before, doc, static_raw=encode(static)))

    def test_exact_p1_local_projection_material_transition(self):
        prior_doc, prior_static = self.historical_stage_a()
        before = leaves_for(prior_doc, prior_static)
        doc, static = self.historical_p1()
        base = leaves_for(doc, static)
        paths = sorted(path for path, _ in M.CFAPI_P1_ADDITIONS)
        self.assertEqual(doc["transition"]["added"], paths)
        self.assertEqual(doc["transition"]["before_shape_sha256"], "e6f0867a11710a27216c449971256bd0f2de0d07f12e616de8b522bde16fd2d1")
        self.assertEqual(doc["transition"]["current_shape_sha256"], "2853a775685b7028179d16b01b0d9c0ace5d223277534b5ede52098197261eb1")
        self.assertEqual(R.digest(R.shape_bytes(shape(before))), doc["transition"]["before_shape_sha256"])
        self.assertEqual(R.digest(R.shape_bytes(shape(base))), doc["transition"]["current_shape_sha256"])
        current = dict(base)
        for path in (self.policy_role, "LICENSING.md", "CMakeLists.txt",
                     "tools/ci/clang_fs_l0_material_enrollment.json"):
            changed_path(current, path)
        result = self.classify(current, before, doc, static_raw=encode(static))
        self.assertEqual((result["decision"], result["changed"], result["shape_changed"]), ("PILOT", 7, True))
        self.assertEqual(sorted(row[0] for row in result["roster"] if row[1]=="ENROLLED_TRANSITION"), paths)
        roles = {name: role for name, _, role in self.doc["rows"]}
        for path in paths:
            self.assertEqual(roles[path], "MATERIAL")
            self.assertEqual(self.classify(self.content_change(path))["roster"], [[path, "MATERIAL"]])
            incomplete = dict(current)
            del incomplete[path]
            self.rejected("route-shape", lambda: self.classify(incomplete, before, doc, static_raw=encode(static)))

    def test_exact_c1_manifest_other_source_enrollment_transition(self):
        prior_doc, prior_static = self.historical_p1()
        before = leaves_for(prior_doc, prior_static)
        manifest = "tools/ci/flitz_source_policy_v2.json"
        doc, static = self.historical_c1()
        base = leaves_for(doc, static)
        self.assertEqual(doc["transition"]["added"], [manifest])
        self.assertEqual(doc["transition"]["before_shape_sha256"], "2853a775685b7028179d16b01b0d9c0ace5d223277534b5ede52098197261eb1")
        self.assertEqual(doc["transition"]["current_shape_sha256"], "41f64d45ac62ee47f734186f468fd01baba9438e003ae03591c1d903b8b473a7")
        self.assertEqual(R.digest(R.shape_bytes(shape(before))), doc["transition"]["before_shape_sha256"])
        self.assertEqual(R.digest(R.shape_bytes(shape(base))), doc["transition"]["current_shape_sha256"])
        current = dict(base)
        for path in (self.policy_role, "LICENSING.md"):
            changed_path(current, path)
        result = self.classify(current, before, doc, static_raw=encode(static))
        self.assertEqual((result["decision"], result["changed"], result["shape_changed"]), ("PILOT", 3, True))
        self.assertEqual(sorted(row[0] for row in result["roster"] if row[1]=="ENROLLED_TRANSITION"), [manifest])
        self.assertIn([manifest, "100644", "OTHER_SELECTED"], self.doc["rows"])
        self.assertEqual(self.classify(self.content_change(manifest))["roster"], [[manifest, "OTHER_SELECTED"]])
        incomplete = dict(current)
        del incomplete[manifest]
        self.rejected("route-shape", lambda: self.classify(incomplete, before, doc, static_raw=encode(static)))
        extra = dict(current)
        extra["tools/ci/foreign-c1.json"] = ("100644", "blob", M.native("blob", b"unapproved"))
        self.rejected("route-shape", lambda: self.classify(extra, before, doc, static_raw=encode(static)))

    def test_exact_mixed_license_archive_other_transition(self):
        old_doc, old_static = self.historical_c1()
        before = leaves_for(old_doc, old_static)
        doc, static = self.historical_mixed()
        base = leaves_for(doc, static)
        archive = "LICENSES/AGPL-3.0.txt"
        self.assertEqual(doc["transition"]["added"], [archive])
        self.assertEqual(doc["transition"]["before_shape_sha256"], "41f64d45ac62ee47f734186f468fd01baba9438e003ae03591c1d903b8b473a7")
        self.assertEqual(doc["transition"]["current_shape_sha256"], "b86160348a13c46b4ea029178d3985754f0e927b9f1dc87d6980affb93e594a4")
        self.assertEqual(R.digest(R.shape_bytes(shape(before))), doc["transition"]["before_shape_sha256"])
        self.assertEqual(R.digest(R.shape_bytes(shape(base))), doc["transition"]["current_shape_sha256"])
        current = dict(base)
        for path in (self.policy_role, "LICENSING.md", "LICENSE"):
            changed_path(current, path)
        result = self.classify(current, before, doc, static_raw=encode(static))
        self.assertEqual((result["decision"], result["changed"], result["shape_changed"]), ("PILOT", 4, True))
        self.assertEqual(sorted(row[0] for row in result["roster"] if row[1]=="ENROLLED_TRANSITION"), [archive])
        self.assertIn([archive, "100644", "OTHER_SELECTED"], self.doc["rows"])
        self.assertEqual(self.classify(self.content_change(archive))["roster"], [[archive, "OTHER_SELECTED"]])
        incomplete = dict(current)
        del incomplete[archive]
        self.rejected("route-shape", lambda: self.classify(incomplete, before, doc, static_raw=encode(static)))
        extra = dict(current)
        extra["LICENSES/foreign-unreviewed.txt"] = ("100644", "blob", M.native("blob", b"unapproved"))
        self.rejected("route-shape", lambda: self.classify(extra, before, doc, static_raw=encode(static)))

    def test_exact_clean_generation_standalone_material_transition(self):
        prior_doc, prior_static = self.historical_mixed()
        before = leaves_for(prior_doc, prior_static)
        doc, static = self.historical_clean_v21()
        base = leaves_for(doc, static)
        paths = sorted(path for path, _ in M.CLEAN_GENERATION_ADDITIONS)
        self.assertEqual(doc["transition"]["added"], paths)
        self.assertEqual(doc["transition"]["before_shape_sha256"], "b86160348a13c46b4ea029178d3985754f0e927b9f1dc87d6980affb93e594a4")
        self.assertEqual(doc["transition"]["current_shape_sha256"], "fb80cba1a79a99df840b30b16d80e909250d254e14c7f61f4ac56dc7d577d6ad")
        self.assertEqual(R.digest(R.shape_bytes(shape(before))), doc["transition"]["before_shape_sha256"])
        self.assertEqual(R.digest(R.shape_bytes(shape(base))), doc["transition"]["current_shape_sha256"])
        current = dict(base)
        for path in (self.policy_role, "LICENSING.md", "README.md", "tools/ci/clang_fs_l0_material_enrollment.json"):
            changed_path(current, path)
        result = self.classify(current, before, doc, static_raw=encode(static))
        self.assertEqual((result["decision"], result["changed"], result["shape_changed"]), ("PILOT", 9, True))
        self.assertEqual(sorted(row[0] for row in result["roster"] if row[1]=="ENROLLED_TRANSITION"), paths)
        roles = {name: role for name, _, role in self.doc["rows"]}
        for path in paths:
            self.assertEqual(roles[path], "MATERIAL")
            self.assertEqual(self.classify(self.content_change(path))["roster"], [[path, "MATERIAL"]])
            incomplete = dict(current)
            del incomplete[path]
            self.rejected("route-shape", lambda: self.classify(incomplete, before, doc, static_raw=encode(static)))
        extra = dict(current)
        extra["src/foreign_clean.cpp"] = ("100644", "blob", M.native("blob", b"unapproved"))
        self.rejected("route-shape", lambda: self.classify(extra, before, doc, static_raw=encode(static)))

    def test_exact_private_history_workflow_other_transition(self):
        prior_doc, prior_static = self.historical_clean_v21()
        before = leaves_for(prior_doc, prior_static)
        doc, static = self.historical_history_v1()
        base = leaves_for(doc, static)
        path = ".github/workflows/flitz-private-history-identity-proof.yml"
        self.assertEqual(doc["transition"]["added"], [path])
        self.assertEqual(doc["transition"]["before_shape_sha256"], "fb80cba1a79a99df840b30b16d80e909250d254e14c7f61f4ac56dc7d577d6ad")
        self.assertEqual(doc["transition"]["current_shape_sha256"], "03c88b9c07686aa41815c8d9c3b42cf3b715537ec5a02d80fb2b0ac015c02322")
        self.assertEqual(R.digest(R.shape_bytes(shape(before))), doc["transition"]["before_shape_sha256"])
        self.assertEqual(R.digest(R.shape_bytes(shape(base))), doc["transition"]["current_shape_sha256"])
        current = dict(base)
        for changed in (self.policy_role, "LICENSING.md"):
            changed_path(current, changed)
        result = self.classify(current, before, doc, static_raw=encode(static))
        self.assertEqual((result["decision"], result["changed"], result["shape_changed"]), ("PILOT", 3, True))
        self.assertEqual(sorted(row[0] for row in result["roster"] if row[1]=="ENROLLED_TRANSITION"), [path])
        self.assertIn([path, "100644", "OTHER_SELECTED"], self.doc["rows"])
        self.assertEqual(self.classify(self.content_change(path))["roster"], [[path, "OTHER_SELECTED"]])
        incomplete = dict(current)
        del incomplete[path]
        self.rejected("route-shape", lambda: self.classify(incomplete, before, doc, static_raw=encode(static)))
        extra = dict(current)
        extra[".github/workflows/foreign-history.yml"] = ("100644", "blob", M.native("blob", b"unapproved"))
        self.rejected("route-shape", lambda: self.classify(extra, before, doc, static_raw=encode(static)))

    def test_exact_combined_recovery_range_material_transition(self):
        prior_doc, prior_static = self.historical_history_v1()
        before = leaves_for(prior_doc, prior_static)
        doc, static = self.historical_combined_v22()
        base = leaves_for(doc, static)
        paths = sorted(path for path, _ in (*M.CLEAN_RECOVERY_ADDITIONS, *M.CLEAN_CFAPI_RANGE_ADDITIONS))
        self.assertEqual(len(paths), 4)
        self.assertEqual(doc["transition"]["added"], paths)
        self.assertEqual(doc["transition"]["before_shape_sha256"], "03c88b9c07686aa41815c8d9c3b42cf3b715537ec5a02d80fb2b0ac015c02322")
        self.assertEqual(doc["transition"]["current_shape_sha256"], "9a1aab87a5935c07b80b8baf730790829a8b41350b1c4ae0a893464ba8c856b6")
        self.assertEqual(R.digest(R.shape_bytes(shape(before))), doc["transition"]["before_shape_sha256"])
        self.assertEqual(R.digest(R.shape_bytes(shape(base))), doc["transition"]["current_shape_sha256"])
        current = dict(base)
        for changed in (self.policy_role, "LICENSING.md", "README.md",
                        "tools/ci/clang_fs_l0_material_enrollment.json", "tests/clean_generation/CMakeLists.txt"):
            changed_path(current, changed)
        result = self.classify(current, before, doc, static_raw=encode(static))
        self.assertEqual((result["decision"], result["changed"], result["shape_changed"]), ("PILOT", 9, True))
        self.assertEqual(sorted(row[0] for row in result["roster"] if row[1]=="ENROLLED_TRANSITION"), paths)
        roles = {name: role for name, _, role in self.doc["rows"]}
        for path in paths:
            self.assertEqual(roles[path], "MATERIAL")
            self.assertEqual(self.classify(self.content_change(path))["roster"], [[path, "MATERIAL"]])
            incomplete = dict(current)
            del incomplete[path]
            self.rejected("route-shape", lambda: self.classify(incomplete, before, doc, static_raw=encode(static)))
        extra = dict(current)
        extra["src/foreign_clean_recovery.cpp"] = ("100644", "blob", M.native("blob", b"unapproved"))
        self.rejected("route-shape", lambda: self.classify(extra, before, doc, static_raw=encode(static)))

    def test_exact_paired_cold_ticket_and_dedicated_workflow_transition(self):
        prior_doc, prior_static = self.historical_combined_v22()
        before = leaves_for(prior_doc, prior_static)
        doc, static = self.historical_cold_ticket_v23()
        base = leaves_for(doc, static)
        material = {path for path, _ in (*M.CLEAN_COLD_REOPEN_ADDITIONS, *M.CLEAN_COLD_TICKET_ADDITIONS)}
        workflow = ".github/workflows/p0-cfapi-standalone-native-transport.yml"
        paths = sorted(material | {workflow})
        self.assertEqual(len(material), 5)
        self.assertEqual(len(paths), 6)
        self.assertEqual(doc["transition"]["added"], paths)
        self.assertEqual(doc["transition"]["before_shape_sha256"], "9a1aab87a5935c07b80b8baf730790829a8b41350b1c4ae0a893464ba8c856b6")
        self.assertEqual(doc["transition"]["current_shape_sha256"], "f232c4da92d1da5a63412b11d9712be1f1fddb6a79905644cb2d999df2d08de0")
        self.assertEqual(R.digest(R.shape_bytes(shape(before))), doc["transition"]["before_shape_sha256"])
        self.assertEqual(R.digest(R.shape_bytes(shape(base))), doc["transition"]["current_shape_sha256"])
        current = dict(base)
        for changed in (self.policy_role, "LICENSING.md", "README.md",
                        "tools/ci/clang_fs_l0_material_enrollment.json",
                        "tests/clean_generation/CMakeLists.txt",
                        ".github/workflows/p0-cfapi-local-compressed-read.yml"):
            changed_path(current, changed)
        result = self.classify(current, before, doc, static_raw=encode(static))
        self.assertEqual((result["decision"], result["changed"], result["shape_changed"]), ("PILOT", 12, True))
        self.assertEqual(sorted(row[0] for row in result["roster"] if row[1]=="ENROLLED_TRANSITION"), paths)
        roles = {name: role for name, _, role in self.doc["rows"]}
        for path in paths:
            expected = "OTHER_SELECTED" if path == workflow else "MATERIAL"
            self.assertEqual(roles[path], expected)
            self.assertEqual(self.classify(self.content_change(path))["roster"], [[path, expected]])
            incomplete = dict(current)
            del incomplete[path]
            self.rejected("route-shape", lambda: self.classify(incomplete, before, doc, static_raw=encode(static)))
        extra = dict(current)
        extra[".github/workflows/foreign_transport.yml"] = ("100644", "blob", M.native("blob", b"unapproved"))
        self.rejected("route-shape", lambda: self.classify(extra, before, doc, static_raw=encode(static)))

    def test_exact_combined_native_transport_vault_request_ledger_transition(self):
        prior_doc, prior_static = self.historical_cold_ticket_v23()
        before = leaves_for(prior_doc, prior_static)
        doc, static = self.historical_native_v24()
        base = leaves_for(doc, static)
        paths = sorted(path for path, _ in (*M.CLEAN_NATIVE_TRANSPORT_ADDITIONS,
                                            *M.CLEAN_NATIVE_VAULT_ADDITIONS,
                                            *M.CLEAN_CFAPI_REQUEST_LEDGER_ADDITIONS))
        self.assertEqual(len(paths), 10)
        self.assertEqual(doc["transition"]["added"], paths)
        self.assertEqual(doc["transition"]["before_shape_sha256"], "f232c4da92d1da5a63412b11d9712be1f1fddb6a79905644cb2d999df2d08de0")
        self.assertEqual(doc["transition"]["current_shape_sha256"], "ca17149781d1fd61199fe62dc24320bef3abe81986296aa977956acb5494817d")
        self.assertEqual(R.digest(R.shape_bytes(shape(before))), doc["transition"]["before_shape_sha256"])
        self.assertEqual(R.digest(R.shape_bytes(shape(base))), doc["transition"]["current_shape_sha256"])
        current = dict(base)
        for changed in (self.policy_role, "LICENSING.md", "README.md",
                        "tools/ci/clang_fs_l0_material_enrollment.json",
                        "tests/clean_generation/CMakeLists.txt"):
            changed_path(current, changed)
        result = self.classify(current, before, doc, static_raw=encode(static))
        self.assertEqual((result["decision"], result["changed"], result["shape_changed"]), ("PILOT", 15, True))
        self.assertEqual(sorted(row[0] for row in result["roster"] if row[1]=="ENROLLED_TRANSITION"), paths)
        roles = {name: role for name, _, role in self.doc["rows"]}
        for path in paths:
            self.assertEqual(roles[path], "MATERIAL")
            self.assertEqual(self.classify(self.content_change(path))["roster"], [[path, "MATERIAL"]])
            incomplete = dict(current)
            del incomplete[path]
            self.rejected("route-shape", lambda: self.classify(incomplete, before, doc, static_raw=encode(static)))
        extra = dict(current)
        extra["src/foreign_native_transport.cpp"] = ("100644", "blob", M.native("blob", b"unapproved"))
        self.rejected("route-shape", lambda: self.classify(extra, before, doc, static_raw=encode(static)))

    def test_exact_combined_store_policy_and_maintained_host_transition(self):
        prior_doc, prior_static = self.historical_native_v24()
        before = leaves_for(prior_doc, prior_static)
        doc, static = self.historical_store_v25()
        base = leaves_for(doc, static)
        material = {path for path, _ in M.STORE_FEATURE_POLICY_ADDITIONS}
        helpers = {"tools/ci/flitz_cfapi_native_host.ps1", "tools/ci/flitz_cfapi_native_vault.ps1"}
        paths = sorted(material | helpers)
        self.assertEqual(len(material), 2)
        self.assertEqual(len(paths), 4)
        self.assertEqual(doc["transition"]["added"], paths)
        self.assertEqual(doc["transition"]["before_shape_sha256"], "ca17149781d1fd61199fe62dc24320bef3abe81986296aa977956acb5494817d")
        self.assertEqual(doc["transition"]["current_shape_sha256"], "b07e93f440d0331f851d1e17a955e1ec68519a79a6e449c3fc14be4361e79cdc")
        self.assertEqual(R.digest(R.shape_bytes(shape(before))), doc["transition"]["before_shape_sha256"])
        self.assertEqual(R.digest(R.shape_bytes(shape(base))), doc["transition"]["current_shape_sha256"])
        current = dict(base)
        for changed in (self.policy_role, "LICENSING.md", "tools/ci/clang_fs_l0_material_enrollment.json",
                        "tests/commerce/CMakeLists.txt"):
            changed_path(current, changed)
        result = self.classify(current, before, doc, static_raw=encode(static))
        self.assertEqual((result["decision"], result["changed"], result["shape_changed"]), ("PILOT", 8, True))
        self.assertEqual(sorted(row[0] for row in result["roster"] if row[1]=="ENROLLED_TRANSITION"), paths)
        roles = {name: role for name, _, role in self.doc["rows"]}
        for path in paths:
            expected = "MATERIAL" if path in material else "OTHER_SELECTED"
            self.assertEqual(roles[path], expected)
            self.assertEqual(self.classify(self.content_change(path))["roster"], [[path, expected]])
            incomplete = dict(current)
            del incomplete[path]
            self.rejected("route-shape", lambda: self.classify(incomplete, before, doc, static_raw=encode(static)))
        extra = dict(current)
        extra["tools/ci/foreign_cfapi_host.ps1"] = ("100644", "blob", M.native("blob", b"unapproved"))
        self.rejected("route-shape", lambda: self.classify(extra, before, doc, static_raw=encode(static)))

    def test_exact_common_retail_source_notice_boundary_transition(self):
        prior_doc, prior_static = self.historical_store_v25()
        before = leaves_for(prior_doc, prior_static)
        doc, static = self.historical_common_retail_v25()
        base = leaves_for(doc, static)
        paths = [
            "tools/ci/flitz_retail_artifact_evidence.py",
            "tools/ci/flitz_retail_source_map.py",
            "tools/ci/test_flitz_retail_artifact_evidence.py",
            "tools/ci/test_flitz_retail_source_map.py",
        ]
        self.assertEqual(doc["transition"]["added"], paths)
        self.assertEqual(doc["transition"]["before_shape_sha256"], "b07e93f440d0331f851d1e17a955e1ec68519a79a6e449c3fc14be4361e79cdc")
        self.assertEqual(doc["transition"]["current_shape_sha256"], "2cec424bc57bfa3771cee3d660ee0e0f7b52292df8c29a0a580037baffbf7bcb")
        self.assertEqual(R.digest(R.shape_bytes(shape(before))), doc["transition"]["before_shape_sha256"])
        self.assertEqual(R.digest(R.shape_bytes(shape(base))), doc["transition"]["current_shape_sha256"])
        current = dict(base)
        for changed in (self.policy_role, "LICENSING.md", "tools/ci/flitz_license_provenance.py",
                        "tools/ci/test_flitz_license_provenance.py"):
            changed_path(current, changed)
        result = self.classify(current, before, doc, static_raw=encode(static))
        self.assertEqual((result["decision"], result["changed"], result["shape_changed"]), ("PILOT", 8, True))
        self.assertEqual(sorted(row[0] for row in result["roster"] if row[1]=="ENROLLED_TRANSITION"), paths)
        for path in paths:
            self.assertIn([path, "100644", "OTHER_SELECTED"], self.doc["rows"])
            self.assertEqual(self.classify(self.content_change(path))["roster"], [[path, "OTHER_SELECTED"]])
            incomplete = dict(current)
            del incomplete[path]
            self.rejected("route-shape", lambda: self.classify(incomplete, before, doc, static_raw=encode(static)))
        extra = dict(current)
        extra["tools/ci/foreign_retail_notice.py"] = ("100644", "blob", M.native("blob", b"unapproved"))
        self.rejected("route-shape", lambda: self.classify(extra, before, doc, static_raw=encode(static)))

    def test_exact_clean_cfapi_emit_material_transition(self):
        prior_doc, prior_static = self.historical_common_retail_v25()
        before = leaves_for(prior_doc, prior_static)
        doc, static = self.historical_emit_v26()
        base = leaves_for(doc, static)
        material = {path for path, _ in M.CLEAN_CFAPI_EMIT_ADDITIONS}
        paths = sorted(material)
        self.assertEqual(material, {"src/clean_cfapi_emit.hpp", "tests/test_clean_cfapi_emit.cpp"})
        self.assertEqual(doc["transition"]["added"], paths)
        self.assertEqual(doc["transition"]["before_shape_sha256"], "2cec424bc57bfa3771cee3d660ee0e0f7b52292df8c29a0a580037baffbf7bcb")
        self.assertEqual(doc["transition"]["current_shape_sha256"], "87e49675bd9eb880206977424f2d8b09f9e931403572f11b6a82d2f978532544")
        self.assertEqual(R.digest(R.shape_bytes(shape(before))), doc["transition"]["before_shape_sha256"])
        self.assertEqual(R.digest(R.shape_bytes(shape(base))), doc["transition"]["current_shape_sha256"])
        current = dict(base)
        for changed in (self.policy_role, "LICENSING.md", "tools/ci/clang_fs_l0_material_enrollment.json",
                        "tests/clean_generation/CMakeLists.txt"):
            changed_path(current, changed)
        result = self.classify(current, before, doc, static_raw=encode(static))
        self.assertEqual((result["decision"], result["changed"], result["shape_changed"]), ("PILOT", 6, True))
        self.assertEqual(sorted(row[0] for row in result["roster"] if row[1]=="ENROLLED_TRANSITION"), paths)
        for path in paths:
            self.assertIn([path, "100644", "MATERIAL"], self.doc["rows"])
            self.assertEqual(self.classify(self.content_change(path))["roster"], [[path, "MATERIAL"]])
            incomplete = dict(current)
            del incomplete[path]
            self.rejected("route-shape", lambda: self.classify(incomplete, before, doc, static_raw=encode(static)))
        extra = dict(current)
        extra["src/foreign_cfapi_emit.cpp"] = ("100644", "blob", M.native("blob", b"unapproved"))
        self.rejected("route-shape", lambda: self.classify(extra, before, doc, static_raw=encode(static)))

    def test_exact_clean_persistent_vault_authority_material_transition(self):
        prior_doc, prior_static = self.historical_emit_v26()
        before = leaves_for(prior_doc, prior_static)
        doc, static = self.historical_persistent_v27()
        base = leaves_for(doc, static)
        material = {path for path, _ in M.CLEAN_PERSISTENT_VAULT_AUTHORITY_ADDITIONS}
        paths = sorted(material)
        self.assertEqual(material, {"src/clean_persistent_vault_authority.hpp", "tests/test_clean_persistent_vault_authority.cpp"})
        self.assertEqual(doc["transition"]["added"], paths)
        self.assertEqual(doc["transition"]["before_shape_sha256"], "87e49675bd9eb880206977424f2d8b09f9e931403572f11b6a82d2f978532544")
        self.assertEqual(doc["transition"]["current_shape_sha256"], "d32fc9e127c9860b3d441f24de7747966505fed0262dfba6628683870ac8a550")
        self.assertEqual(R.digest(R.shape_bytes(shape(before))), doc["transition"]["before_shape_sha256"])
        self.assertEqual(R.digest(R.shape_bytes(shape(base))), doc["transition"]["current_shape_sha256"])
        current = dict(base)
        for changed in (self.policy_role, "LICENSING.md", "tools/ci/clang_fs_l0_material_enrollment.json",
                        "tests/clean_generation/CMakeLists.txt"):
            changed_path(current, changed)
        result = self.classify(current, before, doc, static_raw=encode(static))
        self.assertEqual((result["decision"], result["changed"], result["shape_changed"]), ("PILOT", 6, True))
        self.assertEqual(sorted(row[0] for row in result["roster"] if row[1]=="ENROLLED_TRANSITION"), paths)
        for path in paths:
            self.assertIn([path, "100644", "MATERIAL"], self.doc["rows"])
            self.assertEqual(self.classify(self.content_change(path))["roster"], [[path, "MATERIAL"]])
            incomplete = dict(current)
            del incomplete[path]
            self.rejected("route-shape", lambda: self.classify(incomplete, before, doc, static_raw=encode(static)))
        extra = dict(current)
        extra["src/foreign_persistent_vault.cpp"] = ("100644", "blob", M.native("blob", b"unapproved"))
        self.rejected("route-shape", lambda: self.classify(extra, before, doc, static_raw=encode(static)))

    def test_exact_paired_native_continuation_bridge_ordinary_transition(self):
        prior_doc, prior_static = self.historical_persistent_v27()
        before = leaves_for(prior_doc, prior_static)
        doc, static = self.historical_native_bridge_v28()
        base = leaves_for(doc, static)
        material = {path for path, _ in (*M.CLEAN_NATIVE_COLD_INGEST_ADDITIONS, *M.CLEAN_CFAPI_EMIT_CLAIM_BRIDGE_ADDITIONS)}
        other = {".github/workflows/flitz-clean-native-continuations.yml", "tools/ci/flitz_cfapi_native_cold_ingest.ps1", "tools/ci/flitz_cfapi_native_ordinary_bootstrap.ps1"}
        paths = sorted(material | other)
        self.assertEqual((len(material), len(other), len(paths)), (8, 3, 11))
        self.assertEqual(doc["transition"]["added"], paths)
        self.assertEqual(doc["transition"]["before_shape_sha256"], "d32fc9e127c9860b3d441f24de7747966505fed0262dfba6628683870ac8a550")
        self.assertEqual(doc["transition"]["current_shape_sha256"], "e944ebde31198e5e486510004579b8b0290965f2fd16d199fa8b71bf423be77d")
        self.assertEqual(R.digest(R.shape_bytes(shape(before))), doc["transition"]["before_shape_sha256"])
        self.assertEqual(R.digest(R.shape_bytes(shape(base))), doc["transition"]["current_shape_sha256"])
        current = dict(base)
        for changed in (self.policy_role, "LICENSING.md", "README.md",
                        "tools/ci/clang_fs_l0_material_enrollment.json",
                        "tests/clean_generation/CMakeLists.txt",
                        "tools/ci/flitz_cfapi_native_host.ps1", "tools/ci/flitz_cfapi_native_vault.ps1"):
            changed_path(current, changed)
        result = self.classify(current, before, doc, static_raw=encode(static))
        self.assertEqual((result["decision"], result["changed"], result["shape_changed"]), ("PILOT", 18, True))
        self.assertEqual(sorted(row[0] for row in result["roster"] if row[1]=="ENROLLED_TRANSITION"), paths)
        for path in paths:
            role = "MATERIAL" if path in material else "OTHER_SELECTED"
            self.assertIn([path, "100644", role], doc["rows"])
            changed_only = dict(base)
            changed_path(changed_only, path)
            self.assertEqual(self.classify(changed_only, base, doc, static_raw=encode(static))["roster"], [[path, role]])
            incomplete = dict(current)
            del incomplete[path]
            self.rejected("route-shape", lambda: self.classify(incomplete, before, doc, static_raw=encode(static)))
        extra = dict(current)
        extra["tools/ci/foreign_clean_native.ps1"] = ("100644", "blob", M.native("blob", b"unapproved"))
        self.rejected("route-shape", lambda: self.classify(extra, before, doc, static_raw=encode(static)))

    def test_exact_automatic_sarif_gate_enrollment_transition(self):
        prior_doc, prior_static = self.historical_native_bridge_v28()
        before = leaves_for(prior_doc, prior_static)
        doc, static = self.historical_automatic_sarif_gate()
        base = leaves_for(doc, static)
        paths = list(R.AUTOMATIC_SARIF_GATE_INPUTS)
        self.assertEqual(len(paths), 5)
        self.assertEqual(doc["transition"]["added"], paths)
        self.assertEqual(doc["transition"]["before_shape_sha256"],
                         "e944ebde31198e5e486510004579b8b0290965f2fd16d199fa8b71bf423be77d")
        self.assertEqual(doc["transition"]["current_shape_sha256"],
                         "dbbd4ccc8f668e5844ebaa6c498d1d430f6584f3a6e962ac18c4004da1fca689")
        self.assertEqual(R.digest(R.shape_bytes(shape(before))), doc["transition"]["before_shape_sha256"])
        self.assertEqual(R.digest(R.shape_bytes(shape(base))), doc["transition"]["current_shape_sha256"])
        current = dict(base)
        for changed in (self.policy_role, "LICENSING.md", ".github/workflows/clang-fs-l0-configuration.yml"):
            changed_path(current, changed)
        result = self.classify(current, before, doc, static_raw=encode(static), require_automatic=True)
        self.assertEqual((result["decision"], result["changed"], result["shape_changed"]), ("PILOT", 8, True))
        self.assertEqual(sorted(row[0] for row in result["roster"] if row[1]=="ENROLLED_TRANSITION"), paths)
        for path in paths:
            self.assertIn([path, "100644", "GATE_INPUT"], doc["rows"])
            changed_only = dict(base)
            changed_path(changed_only, path)
            self.assertEqual(self.classify(changed_only, base, doc, static_raw=encode(static),
                                          require_automatic=True)["roster"], [[path, "GATE_INPUT"]])
        # Every nonempty proper subset of the new exact gate is refused.
        for mask in range(1, (1 << len(paths)) - 1):
            partial = copy.deepcopy(doc)
            removed = {path for i, path in enumerate(paths) if mask & (1 << i)}
            partial["rows"] = [row for row in partial["rows"] if row[0] not in removed]
            partial["transition"]["added"] = [path for path in paths if path not in removed]
            self.rejected("route-policy", lambda: R.decode_policy(encode(partial), encode(static), M, G))
        for path in paths:
            bad = copy.deepcopy(doc)
            next(row for row in bad["rows"] if row[0] == path)[2] = "OTHER_SELECTED"
            self.rejected("route-policy", lambda: R.decode_policy(encode(bad), encode(static), M, G))
        # Historical exact old policy remains pure-decodable, not current scanner authority.
        historical = dict(before)
        changed_path(historical, self.gate_role)
        self.assertEqual(self.classify(historical, before, prior_doc, static_raw=encode(prior_static))["decision"],
                         "PILOT")
        self.rejected("route-policy", lambda: self.classify(historical, before, prior_doc,
                      static_raw=encode(prior_static), require_automatic=True))
        mode_bad = copy.deepcopy(doc)
        next(row for row in mode_bad["rows"] if row[0] == paths[0])[1] = "100755"
        self.rejected("route-policy", lambda: self.classify(current, before, mode_bad, static_raw=encode(static), require_automatic=True))


    def test_exact_persistent_native_source_workflow_enrollment_transition(self):
        prior_doc, prior_static = self.historical_automatic_sarif_gate()
        before = leaves_for(prior_doc, prior_static)
        doc, static = self.historical_persistent_native_workflow()
        base = leaves_for(doc, static)
        paths = [".github/workflows/p0-cfapi-persistent-native-vault.yml","tools/ci/flitz_cfapi_native_persistent_bootstrap.ps1"]
        self.assertEqual(doc["transition"]["added"], paths)
        self.assertEqual(doc["transition"]["before_shape_sha256"],
                         "dbbd4ccc8f668e5844ebaa6c498d1d430f6584f3a6e962ac18c4004da1fca689")
        self.assertEqual(doc["transition"]["current_shape_sha256"],
                         "fabf17470450ce4d0d66bcb37f2468f37fcbcdf33e8637d8f2f4288a307e7944")
        self.assertEqual(R.digest(R.shape_bytes(shape(before))), doc["transition"]["before_shape_sha256"])
        self.assertEqual(R.digest(R.shape_bytes(shape(base))), doc["transition"]["current_shape_sha256"])
        current = dict(base)
        for changed in (self.policy_role, "LICENSING.md",
                        ".github/workflows/clang-fs-l0-configuration.yml",
                        "docs/P0_LOCAL_BRIDGE_ROADMAP.md"):
            changed_path(current, changed)
        result = self.classify(current, before, doc, static_raw=encode(static), require_automatic=True)
        self.assertEqual((result["decision"], result["changed"], result["docs"], result["selected"],
                          result["shape_changed"]), ("PILOT", 6, 1, 5, True))
        self.assertEqual(sorted(row[0] for row in result["roster"] if row[1]=="ENROLLED_TRANSITION"), paths)
        for path in paths:
            self.assertIn([path, "100644", "OTHER_SELECTED"], doc["rows"])
            changed_only = dict(base)
            changed_path(changed_only, path)
            self.assertEqual(self.classify(changed_only, base, doc, static_raw=encode(static),
                                          require_automatic=True)["roster"], [[path, "OTHER_SELECTED"]])
            incomplete = dict(current)
            del incomplete[path]
            self.rejected("route-shape", lambda: self.classify(incomplete, before, doc,
                          static_raw=encode(static), require_automatic=True))
        incomplete = dict(current)
        for path in paths:
            del incomplete[path]
        self.rejected("route-shape", lambda: self.classify(incomplete, before, doc,
                      static_raw=encode(static), require_automatic=True))
        extra = dict(current)
        extra["tools/ci/foreign_persistent_bootstrap.ps1"] = ("100644", "blob", M.native("blob", b"unapproved"))
        self.rejected("route-shape", lambda: self.classify(extra, before, doc,
                      static_raw=encode(static), require_automatic=True))
        # Historical five automatic gates remain exactly present; no activation authority.
        for path in R.AUTOMATIC_SARIF_GATE_INPUTS:
            self.assertIn([path, "100644", "GATE_INPUT"], doc["rows"])


    def test_exact_combined_native_persist_metadata_capacity_enrollment_transition(self):
        prior_doc, prior_static = self.historical_persistent_native_workflow()
        before = leaves_for(prior_doc, prior_static)
        doc, static = self.historical_v29()
        base = leaves_for(doc, static)
        material = {path for path, _ in (*M.CLEAN_LOCAL_CAPACITY_ADDITIONS,
                    *M.CLEAN_NATIVE_PERSISTENT_VAULT_ADDITIONS, *M.CLEAN_NATIVE_WRITEBACK_METADATA_ADDITIONS)}
        other = {"tools/ci/flitz_cfapi_native_persistent_receipt.ps1"}
        paths = sorted(material | other)
        self.assertEqual((len(material), len(other), len(paths)), (6, 1, 7))
        self.assertEqual(doc["transition"]["added"], paths)
        self.assertEqual(doc["transition"]["before_shape_sha256"], "fabf17470450ce4d0d66bcb37f2468f37fcbcdf33e8637d8f2f4288a307e7944")
        self.assertEqual(doc["transition"]["current_shape_sha256"], "2a63fc96057c47fa6d5e0fea57d0852fd9c1210809d988015cbb484e87bacbed")
        self.assertEqual(R.digest(R.shape_bytes(shape(before))), doc["transition"]["before_shape_sha256"])
        self.assertEqual(R.digest(R.shape_bytes(shape(base))), doc["transition"]["current_shape_sha256"])
        current = dict(base)
        for path in (self.policy_role, "LICENSING.md", "README.md",
                     "tools/ci/clang_fs_l0_material_enrollment.json", "tests/clean_generation/CMakeLists.txt",
                     "tools/ci/flitz_cfapi_native_host.ps1", "tools/ci/flitz_cfapi_native_vault.ps1",
                     "tools/ci/flitz_cfapi_native_cold_ingest.ps1", "tools/ci/flitz_cfapi_native_ordinary_bootstrap.ps1",
                     ".github/workflows/flitz-clean-native-continuations.yml"):
            changed_path(current, path)
        result = self.classify(current, before, doc, static_raw=encode(static), require_automatic=True)
        self.assertEqual((result["decision"], result["changed"], result["shape_changed"]), ("PILOT", 17, True))
        self.assertEqual(sorted(row[0] for row in result["roster"] if row[1]=="ENROLLED_TRANSITION"), paths)
        for path in paths:
            role = "MATERIAL" if path in material else "OTHER_SELECTED"
            self.assertIn([path, "100644", role], doc["rows"])
            only = dict(base)
            changed_path(only, path)
            self.assertEqual(self.classify(only, base, doc, static_raw=encode(static),
                                          require_automatic=True)["roster"], [[path, role]])
            incomplete = dict(current)
            del incomplete[path]
            self.rejected("route-shape", lambda: self.classify(incomplete, before, doc, static_raw=encode(static), require_automatic=True))
            wrong_role = copy.deepcopy(doc)
            next(row for row in wrong_role["rows"] if row[0] == path)[2] = "OTHER_SELECTED" if path in material else "DOC_ONLY"
            self.rejected("route-policy", lambda: self.classify(current, before, wrong_role, static_raw=encode(static), require_automatic=True))
            wrong_mode = dict(current)
            wrong_mode[path] = ("100755", current[path][1], current[path][2])
            self.rejected("route-shape", lambda: self.classify(wrong_mode, before, doc, static_raw=encode(static), require_automatic=True))
        extra = dict(current)
        extra["tools/ci/foreign_native_relay.ps1"] = ("100644", "blob", M.native("blob", b"unapproved"))
        self.rejected("route-shape", lambda: self.classify(extra, before, doc, static_raw=encode(static), require_automatic=True))


    def test_exact_dirty_writeback_journal_enrollment_transition(self):
        prior_doc, prior_static = self.historical_v29()
        before = leaves_for(prior_doc, prior_static)
        doc, static = self.historical_v30()
        base = leaves_for(doc, static)
        paths = sorted(path for path, _ in M.CLEAN_DIRTY_WRITEBACK_JOURNAL_ADDITIONS)
        self.assertEqual(paths, ["src/clean_dirty_writeback_journal.hpp", "tests/test_clean_dirty_writeback_journal.cpp"])
        self.assertEqual(doc["transition"]["added"], paths)
        self.assertEqual(doc["transition"]["before_shape_sha256"], "2a63fc96057c47fa6d5e0fea57d0852fd9c1210809d988015cbb484e87bacbed")
        self.assertEqual(doc["transition"]["current_shape_sha256"], "61258224d1494ad924a8e1e06f684ec2a4df0522a8c7794d053c09d1bc7df813")
        self.assertEqual(R.digest(R.shape_bytes(shape(before))), doc["transition"]["before_shape_sha256"])
        self.assertEqual(R.digest(R.shape_bytes(shape(base))), doc["transition"]["current_shape_sha256"])
        current = dict(base)
        for path in (self.policy_role, "LICENSING.md", "README.md",
                     "tools/ci/clang_fs_l0_material_enrollment.json", "tests/clean_generation/CMakeLists.txt"):
            changed_path(current, path)
        result = self.classify(current, before, doc, static_raw=encode(static), require_automatic=True)
        self.assertEqual((result["decision"], result["changed"], result["shape_changed"]), ("PILOT", 7, True))
        self.assertEqual(sorted(row[0] for row in result["roster"] if row[1]=="ENROLLED_TRANSITION"), paths)
        for path in paths:
            self.assertIn([path, "100644", "MATERIAL"], doc["rows"])
            only = dict(base)
            changed_path(only, path)
            self.assertEqual(self.classify(only, base, doc, static_raw=encode(static), require_automatic=True)["roster"], [[path, "MATERIAL"]])
            incomplete = dict(current)
            del incomplete[path]
            self.rejected("route-shape", lambda: self.classify(incomplete, before, doc, static_raw=encode(static), require_automatic=True))
            wrong_role = copy.deepcopy(doc)
            next(row for row in wrong_role["rows"] if row[0] == path)[2] = "OTHER_SELECTED"
            self.rejected("route-policy", lambda: self.classify(current, before, wrong_role, static_raw=encode(static), require_automatic=True))
            wrong_mode = dict(current)
            wrong_mode[path] = ("100755", current[path][1], current[path][2])
            self.rejected("route-shape", lambda: self.classify(wrong_mode, before, doc, static_raw=encode(static), require_automatic=True))
        extra = dict(current)
        extra["src/foreign_dirty_journal.hpp"] = ("100644", "blob", M.native("blob", b"unapproved"))
        self.rejected("route-shape", lambda: self.classify(extra, before, doc, static_raw=encode(static), require_automatic=True))


    def test_exact_native_emit_source_workflow_enrollment_transition(self):
        prior_doc, prior_static = self.historical_v30()
        before = leaves_for(prior_doc, prior_static)
        doc, static = self.historical_native_emit_workflow()
        base = leaves_for(doc, static)
        paths = [".github/workflows/p0-cfapi-native-emit.yml", "tools/ci/flitz_cfapi_native_emit_bootstrap.ps1"]
        self.assertEqual(doc["transition"]["added"], paths)
        self.assertEqual(doc["transition"]["before_shape_sha256"], "61258224d1494ad924a8e1e06f684ec2a4df0522a8c7794d053c09d1bc7df813")
        self.assertEqual(doc["transition"]["current_shape_sha256"], "35c01f2d4de5909a0547ab1458b08e2341107ccb34855f611cf76c4976f36e0b")
        self.assertEqual(R.digest(R.shape_bytes(shape(before))), doc["transition"]["before_shape_sha256"])
        self.assertEqual(R.digest(R.shape_bytes(shape(base))), doc["transition"]["current_shape_sha256"])
        current = dict(base)
        for path in (self.policy_role, "LICENSING.md", ".github/workflows/clang-fs-l0-configuration.yml"):
            changed_path(current, path)
        result = self.classify(current, before, doc, static_raw=encode(static), require_automatic=True)
        self.assertEqual((result["decision"], result["changed"], result["docs"], result["selected"],
                          result["shape_changed"]), ("PILOT", 5, 0, 5, True))
        self.assertEqual(sorted(row[0] for row in result["roster"] if row[1]=="ENROLLED_TRANSITION"), paths)
        for path in paths:
            self.assertIn([path, "100644", "OTHER_SELECTED"], doc["rows"])
            only = dict(base)
            changed_path(only, path)
            self.assertEqual(self.classify(only, base, doc, static_raw=encode(static), require_automatic=True)["roster"], [[path, "OTHER_SELECTED"]])
            incomplete = dict(current)
            del incomplete[path]
            self.rejected("route-shape", lambda: self.classify(incomplete, before, doc, static_raw=encode(static), require_automatic=True))
            wrong_role = copy.deepcopy(doc)
            next(row for row in wrong_role["rows"] if row[0] == path)[2] = "DOC_ONLY"
            self.rejected("route-policy", lambda: self.classify(current, before, wrong_role, static_raw=encode(static), require_automatic=True))
            wrong_mode = dict(current)
            wrong_mode[path] = ("100755", current[path][1], current[path][2])
            self.rejected("route-shape", lambda: self.classify(wrong_mode, before, doc, static_raw=encode(static), require_automatic=True))
        incomplete = dict(current)
        for path in paths:
            del incomplete[path]
        self.rejected("route-shape", lambda: self.classify(incomplete, before, doc, static_raw=encode(static), require_automatic=True))
        extra = dict(current)
        extra["tools/ci/foreign_emit_bootstrap.ps1"] = ("100644", "blob", M.native("blob", b"unapproved"))
        self.rejected("route-shape", lambda: self.classify(extra, before, doc, static_raw=encode(static), require_automatic=True))
        for path in R.AUTOMATIC_SARIF_GATE_INPUTS:
            self.assertIn([path, "100644", "GATE_INPUT"], doc["rows"])


    def test_exact_mandatory_style_source_workflow_enrollment_transition(self):
        prior_doc, prior_static = self.historical_native_emit_workflow()
        before = leaves_for(prior_doc, prior_static)
        doc, static = self.historical_mandatory_style_workflow()
        base = leaves_for(doc, static)
        path = ".github/workflows/flitz-mandatory-development-tool-style-qualification.yml"
        self.assertEqual(doc["transition"]["added"], [path])
        self.assertEqual(doc["transition"]["before_shape_sha256"], "35c01f2d4de5909a0547ab1458b08e2341107ccb34855f611cf76c4976f36e0b")
        self.assertEqual(doc["transition"]["current_shape_sha256"], "b30d1ee7a6d80f8bc88b7fdb5b8548893a74b5e1f5ec69ecb58980a3edaa70b4")
        self.assertEqual(R.digest(R.shape_bytes(shape(before))), doc["transition"]["before_shape_sha256"])
        self.assertEqual(R.digest(R.shape_bytes(shape(base))), doc["transition"]["current_shape_sha256"])
        current = dict(base)
        for changed in (self.policy_role, "LICENSING.md", ".gitattributes",
                        ".github/workflows/clang-fs-l0-configuration.yml"):
            changed_path(current, changed)
        result = self.classify(current, before, doc, static_raw=encode(static), require_automatic=True)
        self.assertEqual((result["decision"], result["changed"], result["docs"], result["selected"],
                          result["shape_changed"]), ("PILOT", 5, 0, 5, True))
        self.assertEqual([row[0] for row in result["roster"] if row[1]=="ENROLLED_TRANSITION"], [path])
        self.assertIn([path, "100644", "OTHER_SELECTED"], doc["rows"])
        only = dict(base)
        changed_path(only, path)
        self.assertEqual(self.classify(only, base, doc, static_raw=encode(static), require_automatic=True)["roster"], [[path, "OTHER_SELECTED"]])
        incomplete = dict(current)
        del incomplete[path]
        self.rejected("route-shape", lambda: self.classify(incomplete, before, doc, static_raw=encode(static), require_automatic=True))
        wrong_role = copy.deepcopy(doc)
        next(row for row in wrong_role["rows"] if row[0] == path)[2] = "DOC_ONLY"
        self.rejected("route-policy", lambda: self.classify(current, before, wrong_role, static_raw=encode(static), require_automatic=True))
        wrong_mode = dict(current)
        wrong_mode[path] = ("100755", current[path][1], current[path][2])
        self.rejected("route-shape", lambda: self.classify(wrong_mode, before, doc, static_raw=encode(static), require_automatic=True))
        extra = dict(current)
        extra[".github/workflows/foreign_mandatory_style.yml"] = ("100644", "blob", M.native("blob", b"unapproved"))
        self.rejected("route-shape", lambda: self.classify(extra, before, doc, static_raw=encode(static), require_automatic=True))
        for gate_path in R.AUTOMATIC_SARIF_GATE_INPUTS:
            self.assertIn([gate_path, "100644", "GATE_INPUT"], doc["rows"])


    def test_exact_independent_clean_product_seed_enrollment_transition(self):
        prior_doc, prior_static = self.historical_mandatory_style_workflow()
        before = leaves_for(prior_doc, prior_static)
        doc, static = self.historical_clean_product_seed()
        base = leaves_for(doc, static)
        paths = sorted(path for path, _ in M.CLEAN_PRODUCT_SEED_ADDITIONS)
        self.assertEqual(paths, ["clean_product/CMakeLists.txt", "src/clean_file_core.cpp",
                                 "src/clean_file_core.hpp", "src/clean_file_dev_linux.cpp",
                                 "tests/test_clean_file_core.cpp"])
        self.assertEqual(doc["transition"]["added"], paths)
        self.assertEqual(doc["transition"]["before_shape_sha256"], "b30d1ee7a6d80f8bc88b7fdb5b8548893a74b5e1f5ec69ecb58980a3edaa70b4")
        self.assertEqual(doc["transition"]["current_shape_sha256"], "b1b9cc67bd981948c0bc7efd1467f6d1cb9f783de44e73fdb820baa408722736")
        self.assertEqual(R.digest(R.shape_bytes(shape(before))), doc["transition"]["before_shape_sha256"])
        self.assertEqual(R.digest(R.shape_bytes(shape(base))), doc["transition"]["current_shape_sha256"])
        current = dict(base)
        for changed in (self.policy_role, "LICENSING.md", ".gitattributes", "tools/ci/clang_fs_l0_material_enrollment.json",
                        ".github/workflows/clang-fs-l0-configuration.yml"):
            changed_path(current, changed)
        result = self.classify(current, before, doc, static_raw=encode(static), require_automatic=True)
        self.assertEqual((result["decision"], result["changed"], result["docs"], result["selected"],
                          result["shape_changed"]), ("PILOT", 10, 0, 10, True))
        self.assertEqual(sorted(row[0] for row in result["roster"] if row[1]=="ENROLLED_TRANSITION"), paths)
        for path in paths:
            self.assertIn([path, "100644", "MATERIAL"], doc["rows"])
            only = dict(base)
            changed_path(only, path)
            self.assertEqual(self.classify(only, base, doc, static_raw=encode(static), require_automatic=True)["roster"], [[path, "MATERIAL"]])
            incomplete = dict(current)
            del incomplete[path]
            self.rejected("route-shape", lambda: self.classify(incomplete, before, doc, static_raw=encode(static), require_automatic=True))
            wrong_role = copy.deepcopy(doc)
            next(row for row in wrong_role["rows"] if row[0] == path)[2] = "OTHER_SELECTED"
            self.rejected("route-policy", lambda: self.classify(current, before, wrong_role, static_raw=encode(static), require_automatic=True))
            wrong_mode = dict(current)
            wrong_mode[path] = ("100755", current[path][1], current[path][2])
            self.rejected("route-shape", lambda: self.classify(wrong_mode, before, doc, static_raw=encode(static), require_automatic=True))
        missing_all = dict(current)
        for path in paths:
            del missing_all[path]
        self.rejected("route-shape", lambda: self.classify(missing_all, before, doc, static_raw=encode(static), require_automatic=True))
        extra = dict(current)
        extra["clean_product/unapproved.cpp"] = ("100644", "blob", M.native("blob", b"unapproved"))
        self.rejected("route-shape", lambda: self.classify(extra, before, doc, static_raw=encode(static), require_automatic=True))
        for path in R.AUTOMATIC_SARIF_GATE_INPUTS:
            self.assertIn([path, "100644", "GATE_INPUT"], doc["rows"])


    def test_exact_common_gitleaks_source_policy_enrollment_transition(self):
        prior_doc, prior_static = self.historical_clean_product_seed()
        before = leaves_for(prior_doc, prior_static)
        doc, static = self.historical_common_gitleaks()
        base = leaves_for(doc, static)
        paths = [".github/gitleaks.toml",
                 "tools/ci/flitz_gitleaks_boundary.py",
                 "tools/ci/test_flitz_gitleaks_boundary.py"]
        self.assertEqual(doc["transition"]["added"], paths)
        self.assertEqual(doc["transition"]["before_shape_sha256"], "b1b9cc67bd981948c0bc7efd1467f6d1cb9f783de44e73fdb820baa408722736")
        self.assertEqual(doc["transition"]["current_shape_sha256"], "d850ca29aca40ba95414d7c2d469d1a4cd12bfaafc6639bf07c986aa14792fea")
        self.assertEqual(R.digest(R.shape_bytes(shape(before))), doc["transition"]["before_shape_sha256"])
        self.assertEqual(R.digest(R.shape_bytes(shape(base))), doc["transition"]["current_shape_sha256"])
        current = dict(base)
        for changed in (self.policy_role, "LICENSING.md", ".gitattributes",
                        ".github/workflows/flitz-security-coverage-receipt.yml",
                        ".github/workflows/clang-fs-l0-configuration.yml"):
            changed_path(current, changed)
        result = self.classify(current, before, doc, static_raw=encode(static), require_automatic=True)
        self.assertEqual((result["decision"], result["changed"], result["docs"], result["selected"],
                          result["shape_changed"]), ("PILOT", 8, 0, 8, True))
        self.assertEqual(sorted(row[0] for row in result["roster"] if row[1]=="ENROLLED_TRANSITION"), paths)
        for path in paths:
            self.assertIn([path,"100644","OTHER_SELECTED"], doc["rows"])
            only=dict(base);changed_path(only,path)
            self.assertEqual(self.classify(only,base,doc,static_raw=encode(static),require_automatic=True)["roster"], [[path, "OTHER_SELECTED"]])
            incomplete = dict(current)
            del incomplete[path]
            self.rejected("route-shape", lambda: self.classify(incomplete, before, doc, static_raw=encode(static), require_automatic=True))
            wrong_role = copy.deepcopy(doc)
            next(row for row in wrong_role["rows"] if row[0] == path)[2] = "DOC_ONLY"
            self.rejected("route-policy", lambda: self.classify(current, before, wrong_role, static_raw=encode(static), require_automatic=True))
            wrong_mode = dict(current)
            wrong_mode[path] = ("100755", current[path][1], current[path][2])
            self.rejected("route-shape", lambda: self.classify(wrong_mode, before, doc, static_raw=encode(static), require_automatic=True))
        incomplete = dict(current)
        for path in paths:
            del incomplete[path]
        self.rejected("route-shape", lambda: self.classify(incomplete, before, doc, static_raw=encode(static), require_automatic=True))
        extra = dict(current)
        extra[".gitleaksignore"] = ("100644", "blob", M.native("blob", b"unapproved"))
        self.rejected("route-shape", lambda: self.classify(extra, before, doc, static_raw=encode(static), require_automatic=True))
        for path in prior_doc["transition"]["added"]:
            self.assertIn([path, "100644", "MATERIAL"], doc["rows"])
        for gate_path in R.AUTOMATIC_SARIF_GATE_INPUTS:
            self.assertIn([gate_path, "100644", "GATE_INPUT"], doc["rows"])


    def test_exact_common_mandatory_tool_source_enrollment_transition(self):
        prior_doc, prior_static = self.historical_common_gitleaks()
        before = leaves_for(prior_doc, prior_static)
        doc, static = self.historical_common_mandatory()
        base = leaves_for(doc, static)
        paths = [".github/workflows/flitz-mandatory-development-tools.yml",
                 "tools/ci/flitz_mandatory_development_tool_route.py",
                 "tools/ci/flitz_mandatory_development_tools.json",
                 "tools/ci/test_flitz_mandatory_development_tool_route.py"]
        self.assertEqual(doc["transition"]["added"], paths)
        self.assertEqual(doc["transition"]["before_shape_sha256"], "d850ca29aca40ba95414d7c2d469d1a4cd12bfaafc6639bf07c986aa14792fea")
        self.assertEqual(doc["transition"]["current_shape_sha256"], "5b26fcade75ea92a9e5af75ead6779822b958653df33f5a866b1a652f182137d")
        self.assertEqual(R.digest(R.shape_bytes(shape(before))), doc["transition"]["before_shape_sha256"])
        self.assertEqual(R.digest(R.shape_bytes(shape(base))), doc["transition"]["current_shape_sha256"])
        current = dict(base)
        for changed in (self.policy_role, "LICENSING.md", ".gitattributes",
                        "AGENTS.md", ".github/workflows/clang-fs-l0-configuration.yml"):
            changed_path(current, changed)
        result = self.classify(current, before, doc, static_raw=encode(static), require_automatic=True)
        self.assertEqual((result["decision"], result["changed"], result["docs"], result["selected"],
                          result["shape_changed"]), ("PILOT", 9, 0, 9, True))
        self.assertEqual(sorted(row[0] for row in result["roster"] if row[1]=="ENROLLED_TRANSITION"), paths)
        for path in paths:
            self.assertIn([path,"100644","OTHER_SELECTED"], doc["rows"])
            only=dict(base);changed_path(only,path)
            self.assertEqual(self.classify(only,base,doc,static_raw=encode(static),require_automatic=True)["roster"], [[path,"OTHER_SELECTED"]])
            incomplete = dict(current)
            del incomplete[path]
            self.rejected("route-shape", lambda: self.classify(incomplete,before,doc,static_raw=encode(static),require_automatic=True))
            wrong_role = copy.deepcopy(doc)
            next(row for row in wrong_role["rows"] if row[0]==path)[2]="DOC_ONLY"
            self.rejected("route-policy", lambda: self.classify(current,before,wrong_role,static_raw=encode(static),require_automatic=True))
            wrong_mode=dict(current)
            wrong_mode[path]=("100755",current[path][1],current[path][2])
            self.rejected("route-shape", lambda: self.classify(wrong_mode,before,doc,static_raw=encode(static),require_automatic=True))
        missing=dict(current)
        for path in paths:
            del missing[path]
        self.rejected("route-shape", lambda: self.classify(missing,before,doc,static_raw=encode(static),require_automatic=True))
        extra=dict(current)
        extra["tools/ci/unapproved_tool.py"]=("100644","blob",M.native("blob",b"unapproved"))
        self.rejected("route-shape", lambda: self.classify(extra,before,doc,static_raw=encode(static),require_automatic=True))
        for path in prior_doc["transition"]["added"]:
            self.assertIn([path,"100644","OTHER_SELECTED"],doc["rows"])
        for gate_path in R.AUTOMATIC_SARIF_GATE_INPUTS:
            self.assertIn([gate_path,"100644","GATE_INPUT"],doc["rows"])


    def test_exact_bounded_compression_and_inert_cmake_source_enrollment_transition(self):
        prior_doc, prior_static = self.historical_common_mandatory()
        before = leaves_for(prior_doc, prior_static)
        doc, static = self.historical_bounded_research()
        base = leaves_for(doc, static)
        research = sorted(path for path, _ in M.CLEAN_BOUNDED_COMPRESSION_RESEARCH_ADDITIONS)
        self.assertEqual(research, ["src/clean_pair_residual_research.hpp","src/clean_shift_edit_envelope.hpp","src/clean_shift_edit_research.hpp","tests/clean_shift_edit_research_oracle.hpp","tests/test_clean_pair_residual_research.cpp","tests/test_clean_shift_edit_envelope.cpp","tests/test_clean_shift_edit_research.cpp"])
        extras = ["tools/ci/flitz_clean_product_cmake_observation.py","tools/ci/test_flitz_clean_product_cmake_observation.py"]
        paths = sorted(research + extras)
        self.assertEqual(doc["transition"]["added"], paths)
        self.assertEqual(doc["transition"]["before_shape_sha256"], "5b26fcade75ea92a9e5af75ead6779822b958653df33f5a866b1a652f182137d")
        self.assertEqual(doc["transition"]["current_shape_sha256"], "676748a220e090edee47ca8c9ea191df788c6aa99f4a674fc4132c65325cd3c8")
        self.assertEqual(R.digest(R.shape_bytes(shape(before))), doc["transition"]["before_shape_sha256"])
        self.assertEqual(R.digest(R.shape_bytes(shape(base))), doc["transition"]["current_shape_sha256"])
        current = dict(base)
        for changed in (self.policy_role, "LICENSING.md", ".gitattributes",
                        "README.md", "tools/ci/clang_fs_l0_material_enrollment.json",
                        "tests/clean_generation/CMakeLists.txt",
                        ".github/workflows/flitz-security-coverage-receipt.yml",
                        ".github/workflows/clang-fs-l0-configuration.yml"):
            changed_path(current, changed)
        result = self.classify(current,before,doc,static_raw=encode(static),require_automatic=True)
        self.assertEqual((result["decision"],result["changed"],result["docs"],result["selected"],result["shape_changed"]),
                         ("PILOT",17,1,16,True))
        self.assertEqual(sorted(row[0] for row in result["roster"] if row[1]=="ENROLLED_TRANSITION"),paths)
        for path in paths:
            role="MATERIAL" if path in research else "OTHER_SELECTED"
            self.assertIn([path,"100644",role],doc["rows"])
            only=dict(base);changed_path(only,path)
            self.assertEqual(self.classify(only,base,doc,static_raw=encode(static),require_automatic=True)["roster"],[[path,role]])
            missing=dict(current);del missing[path]
            self.rejected("route-shape",lambda:self.classify(missing,before,doc,static_raw=encode(static),require_automatic=True))
            wrong_role=copy.deepcopy(doc)
            next(row for row in wrong_role["rows"] if row[0]==path)[2]="OTHER_SELECTED" if role=="MATERIAL" else "DOC_ONLY"
            self.rejected("route-policy",lambda:self.classify(current,before,wrong_role,static_raw=encode(static),require_automatic=True))
            wrong_mode=dict(current);wrong_mode[path]=("100755",current[path][1],current[path][2])
            self.rejected("route-shape",lambda:self.classify(wrong_mode,before,doc,static_raw=encode(static),require_automatic=True))
        missing=dict(current)
        for path in paths:
            del missing[path]
        self.rejected("route-shape",lambda:self.classify(missing,before,doc,static_raw=encode(static),require_automatic=True))
        unapproved=dict(current)
        unapproved["src/unapproved_compression.cpp"]=("100644","blob",M.native("blob",b"unapproved"))
        self.rejected("route-shape",lambda:self.classify(unapproved,before,doc,static_raw=encode(static),require_automatic=True))
        for path in prior_doc["transition"]["added"]:
            self.assertIn([path,"100644","OTHER_SELECTED"],doc["rows"])
        for gate_path in R.AUTOMATIC_SARIF_GATE_INPUTS:
            self.assertIn([gate_path,"100644","GATE_INPUT"],doc["rows"])


    def test_exact_committed_readonly_snapshot_source_enrollment_transition(self):
        prior_doc, prior_static = self.historical_bounded_research()
        before = leaves_for(prior_doc, prior_static)
        doc, static = self.historical_committed_snapshot()
        base = leaves_for(doc, static)
        paths = sorted(path for path, _ in M.CLEAN_COMMITTED_READONLY_SNAPSHOT_ADDITIONS)
        self.assertEqual(paths, ["src/clean_committed_readonly_snapshot.hpp",
                                 "tests/test_clean_committed_readonly_snapshot.cpp"])
        self.assertEqual(doc["transition"]["added"], paths)
        self.assertEqual(doc["transition"]["before_shape_sha256"], "676748a220e090edee47ca8c9ea191df788c6aa99f4a674fc4132c65325cd3c8")
        self.assertEqual(doc["transition"]["current_shape_sha256"], "5e8d36f34dd4d00abfe98113495991c2695d78436d0f0a672f26f132adaac5ac")
        self.assertEqual(R.digest(R.shape_bytes(shape(before))), doc["transition"]["before_shape_sha256"])
        self.assertEqual(R.digest(R.shape_bytes(shape(base))), doc["transition"]["current_shape_sha256"])
        current = dict(base)
        for changed in (self.policy_role, "LICENSING.md", ".gitattributes",
                        "README.md", "tools/ci/clang_fs_l0_material_enrollment.json",
                        "tests/clean_generation/CMakeLists.txt",
                        ".github/workflows/clang-fs-l0-configuration.yml"):
            changed_path(current, changed)
        result = self.classify(current,before,doc,static_raw=encode(static),require_automatic=True)
        self.assertEqual((result["decision"],result["changed"],result["docs"],result["selected"],result["shape_changed"]),
                         ("PILOT",9,1,8,True))
        self.assertEqual(sorted(row[0] for row in result["roster"] if row[1]=="ENROLLED_TRANSITION"),paths)
        for path in paths:
            self.assertIn([path,"100644","MATERIAL"],doc["rows"])
            only=dict(base);changed_path(only,path)
            self.assertEqual(self.classify(only,base,doc,static_raw=encode(static),require_automatic=True)["roster"],[[path,"MATERIAL"]])
            missing=dict(current);del missing[path]
            self.rejected("route-shape",lambda:self.classify(missing,before,doc,static_raw=encode(static),require_automatic=True))
            wrong_role=copy.deepcopy(doc)
            next(row for row in wrong_role["rows"] if row[0]==path)[2]="OTHER_SELECTED"
            self.rejected("route-policy",lambda:self.classify(current,before,wrong_role,static_raw=encode(static),require_automatic=True))
            wrong_mode=dict(current);wrong_mode[path]=("100755",current[path][1],current[path][2])
            self.rejected("route-shape",lambda:self.classify(wrong_mode,before,doc,static_raw=encode(static),require_automatic=True))
        missing=dict(current)
        for path in paths:
            del missing[path]
        self.rejected("route-shape",lambda:self.classify(missing,before,doc,static_raw=encode(static),require_automatic=True))
        extra=dict(current)
        extra["src/unapproved_snapshot.cpp"]=("100644","blob",M.native("blob",b"unapproved"))
        self.rejected("route-shape",lambda:self.classify(extra,before,doc,static_raw=encode(static),require_automatic=True))
        for path in prior_doc["transition"]["added"]:
            role="OTHER_SELECTED" if path.startswith("tools/ci/") else "MATERIAL"
            self.assertIn([path,"100644",role],doc["rows"])
        for gate_path in R.AUTOMATIC_SARIF_GATE_INPUTS:
            self.assertIn([gate_path,"100644","GATE_INPUT"],doc["rows"])


    def test_exact_shared_commerce_document_enrollment_transition(self):
        prior_doc, prior_static = self.historical_committed_snapshot()
        before = leaves_for(prior_doc, prior_static)
        doc, static = self.historical_shared_commerce()
        base = leaves_for(doc, static)
        path = "docs/STORE_ENTITLEMENT_READINESS.md"
        material_paths = ["include/flitz/commerce/store_feature_policy.hpp",
                          "tests/store_feature_policy_tests.cpp"]
        self.assertEqual(doc["transition"]["added"],[path])
        self.assertEqual(doc["transition"]["before_shape_sha256"],"5e8d36f34dd4d00abfe98113495991c2695d78436d0f0a672f26f132adaac5ac")
        self.assertEqual(doc["transition"]["current_shape_sha256"],"2abd2074773cc46fba0c0eeffc43ee42b307254346a5eeb4ee65787dbdaa4ca3")
        self.assertEqual(R.digest(R.shape_bytes(shape(before))),doc["transition"]["before_shape_sha256"])
        self.assertEqual(R.digest(R.shape_bytes(shape(base))),doc["transition"]["current_shape_sha256"])
        self.assertIn([path,"100644","DOC_ONLY"],doc["rows"])
        for p in material_paths:
            self.assertIn([p,"100644","MATERIAL"],doc["rows"])
        current=dict(base)
        for changed in (self.policy_role,".gitattributes","LICENSING.md","docs/README.md",*material_paths):
            changed_path(current,changed)
        result=self.classify(current,before,doc,static_raw=encode(static),require_automatic=True)
        self.assertEqual((result["decision"],result["changed"],result["docs"],result["selected"],result["shape_changed"]),
                         ("PILOT",7,1,6,True))
        self.assertIn([path,"ENROLLED_TRANSITION"],result["roster"])
        for p in material_paths:
            self.assertIn([p,"MATERIAL"],result["roster"])
            only=dict(base);changed_path(only,p)
            self.assertEqual(self.classify(only,base,doc,static_raw=encode(static))["roster"],[[p,"MATERIAL"]])
        only=dict(base);changed_path(only,path)
        follow=self.classify(only,base,doc,static_raw=encode(static))
        self.assertEqual((follow["decision"],follow["docs"],follow["selected"]),("NOT_SELECTED",1,0))
        missing=dict(current);del missing[path]
        self.rejected("route-shape",lambda:self.classify(missing,before,doc,static_raw=encode(static),require_automatic=True))
        wrong_mode=dict(current);wrong_mode[path]=("100755",current[path][1],current[path][2])
        self.rejected("route-shape",lambda:self.classify(wrong_mode,before,doc,static_raw=encode(static),require_automatic=True))
        for role in ("MATERIAL","GATE_INPUT"):
            wrong_role=copy.deepcopy(doc)
            next(row for row in wrong_role["rows"] if row[0]==path)[2]=role
            self.rejected("route-policy",lambda:self.classify(current,before,wrong_role,static_raw=encode(static),require_automatic=True))
        extra=dict(current)
        extra["docs/UNAPPROVED_COMMERCE.md"]=("100644","blob",M.native("blob",b"unapproved"))
        self.rejected("route-shape",lambda:self.classify(extra,before,doc,static_raw=encode(static),require_automatic=True))
        for p in prior_doc["transition"]["added"]:
            self.assertIn([p,"100644","MATERIAL"],doc["rows"])
        for p in R.AUTOMATIC_SARIF_GATE_INPUTS:
            self.assertIn([p,"100644","GATE_INPUT"],doc["rows"])


    def test_exact_dormant_snapshot_relay_source_enrollment_transition(self):
        prior_doc, prior_static=self.historical_shared_commerce()
        before=leaves_for(prior_doc,prior_static)
        doc, static=self.historical_snapshot_relay()
        base=leaves_for(doc,static)
        paths=[".github/workflows/p0-cfapi-snapshot-relay-pure.yml",
               "tools/ci/flitz_cfapi_native_snapshot_receipt.ps1"]
        self.assertEqual(doc["transition"]["added"],paths)
        self.assertEqual(doc["transition"]["before_shape_sha256"],"2abd2074773cc46fba0c0eeffc43ee42b307254346a5eeb4ee65787dbdaa4ca3")
        self.assertEqual(doc["transition"]["current_shape_sha256"],"df60a283268b796c2382ef7a45124675f27ae437d0a63eba2180fccb42cb651c")
        self.assertEqual(R.digest(R.shape_bytes(shape(before))),doc["transition"]["before_shape_sha256"])
        self.assertEqual(R.digest(R.shape_bytes(shape(base))),doc["transition"]["current_shape_sha256"])
        current=dict(base)
        for changed in (self.policy_role,"LICENSING.md",".gitattributes"):
            changed_path(current,changed)
        result=self.classify(current,before,doc,static_raw=encode(static),require_automatic=True)
        self.assertEqual((result["decision"],result["changed"],result["docs"],result["selected"],result["shape_changed"]),
                         ("PILOT",5,0,5,True))
        self.assertEqual(sorted(row[0] for row in result["roster"] if row[1]=="ENROLLED_TRANSITION"),paths)
        for path in paths:
            self.assertIn([path,"100644","OTHER_SELECTED"],doc["rows"])
            only=dict(base);changed_path(only,path)
            self.assertEqual(self.classify(only,base,doc,static_raw=encode(static))["roster"],[[path,"OTHER_SELECTED"]])
            missing=dict(current);del missing[path]
            self.rejected("route-shape",lambda:self.classify(missing,before,doc,static_raw=encode(static),require_automatic=True))
            wrong_mode=dict(current);wrong_mode[path]=("100755",current[path][1],current[path][2])
            self.rejected("route-shape",lambda:self.classify(wrong_mode,before,doc,static_raw=encode(static),require_automatic=True))
            for role in ("DOC_ONLY","MATERIAL"):
                wrong_role=copy.deepcopy(doc)
                next(row for row in wrong_role["rows"] if row[0]==path)[2]=role
                self.rejected("route-policy",lambda:self.classify(current,before,wrong_role,static_raw=encode(static),require_automatic=True))
        missing=dict(current)
        for path in paths:
            del missing[path]
        self.rejected("route-shape",lambda:self.classify(missing,before,doc,static_raw=encode(static),require_automatic=True))
        extra=dict(current);extra["tools/ci/unapproved_relay.ps1"]=("100644","blob",M.native("blob",b"unapproved"))
        self.rejected("route-shape",lambda:self.classify(extra,before,doc,static_raw=encode(static),require_automatic=True))
        self.assertIn(["docs/STORE_ENTITLEMENT_READINESS.md","100644","DOC_ONLY"],doc["rows"])
        for path in R.AUTOMATIC_SARIF_GATE_INPUTS:
            self.assertIn([path,"100644","GATE_INPUT"],doc["rows"])


    def test_exact_native_snapshot_regression_source_enrollment_transition(self):
        prior_doc, prior_static = self.historical_snapshot_relay()
        before = leaves_for(prior_doc, prior_static)
        doc, static = self.historical_native_snapshot_regression()
        base = leaves_for(doc, static)
        paths = sorted(path for path, _ in M.CLEAN_NATIVE_SNAPSHOT_REGRESSION_ADDITIONS)
        self.assertEqual(paths, ["src/clean_native_committed_snapshot.hpp",
                                 "src/clean_snapshot_journal_token.hpp"])
        self.assertEqual(doc["transition"]["added"], paths)
        self.assertEqual(doc["transition"]["before_shape_sha256"], "df60a283268b796c2382ef7a45124675f27ae437d0a63eba2180fccb42cb651c")
        self.assertEqual(doc["transition"]["current_shape_sha256"], "8f5ab07db7f0c83770e7acce31f75e3ca46a49f605dd67a4b511b2c4f1ba280f")
        self.assertEqual(R.digest(R.shape_bytes(shape(before))), doc["transition"]["before_shape_sha256"])
        self.assertEqual(R.digest(R.shape_bytes(shape(base))), doc["transition"]["current_shape_sha256"])
        changed_paths = (self.policy_role, "LICENSING.md", ".gitattributes",
                         "README.md", "tools/ci/clang_fs_l0_material_enrollment.json",
                         "src/clean_native_persistent_vault.cpp",
                         "tools/ci/flitz_cfapi_native_vault.ps1",
                         "tools/ci/flitz_cfapi_native_persistent_receipt.ps1",
                         "tools/ci/flitz_cfapi_native_ordinary_bootstrap.ps1",
                         ".github/workflows/flitz-clean-native-continuations.yml",
                         ".github/workflows/clang-fs-l0-configuration.yml")
        current = dict(base)
        for changed in changed_paths:
            changed_path(current,changed)
        result = self.classify(current,before,doc,static_raw=encode(static),require_automatic=True)
        self.assertEqual((result["decision"],result["changed"],result["docs"],result["selected"],result["shape_changed"]),
                         ("PILOT",13,1,12,True))
        self.assertEqual(sorted(row[0] for row in result["roster"] if row[1]=="ENROLLED_TRANSITION"),paths)
        for path in paths:
            self.assertIn([path,"100644","MATERIAL"],doc["rows"])
            only=dict(base);changed_path(only,path)
            self.assertEqual(self.classify(only,base,doc,static_raw=encode(static))["roster"],[[path,"MATERIAL"]])
            missing=dict(current);del missing[path]
            self.rejected("route-shape",lambda:self.classify(missing,before,doc,static_raw=encode(static),require_automatic=True))
            for role in ("OTHER_SELECTED","DOC_ONLY"):
                wrong_role=copy.deepcopy(doc)
                next(row for row in wrong_role["rows"] if row[0]==path)[2]=role
                self.rejected("route-policy",lambda:self.classify(current,before,wrong_role,static_raw=encode(static),require_automatic=True))
            wrong_mode=dict(current);wrong_mode[path]=("100755",current[path][1],current[path][2])
            self.rejected("route-shape",lambda:self.classify(wrong_mode,before,doc,static_raw=encode(static),require_automatic=True))
        missing=dict(current)
        for path in paths:
            del missing[path]
        self.rejected("route-shape",lambda:self.classify(missing,before,doc,static_raw=encode(static),require_automatic=True))
        extra=dict(current)
        extra["src/unapproved_native_snapshot.hpp"]=("100644","blob",M.native("blob",b"unapproved"))
        self.rejected("route-shape",lambda:self.classify(extra,before,doc,static_raw=encode(static),require_automatic=True))
        for path in prior_doc["transition"]["added"]:
            self.assertIn([path,"100644","OTHER_SELECTED"],doc["rows"])
        self.assertIn(["src/clean_native_persistent_vault.cpp","100644","MATERIAL"],doc["rows"])
        for path in R.AUTOMATIC_SARIF_GATE_INPUTS:
            self.assertIn([path,"100644","GATE_INPUT"],doc["rows"])


    def test_exact_portable_native_cancel_model_source_enrollment_transition(self):
        doc, static = self.historical_native_cancel_model()
        base = leaves_for(doc, static)
        prior_doc, prior_static = self.historical_native_snapshot_regression()
        before = leaves_for(prior_doc, prior_static)
        paths = sorted(path for path, _ in M.CLEAN_NATIVE_CANCEL_MODEL_ADDITIONS)
        self.assertEqual(paths, ["src/clean_native_cancel_model.hpp",
                                 "tests/test_clean_native_cancel_model.cpp"])
        self.assertEqual(doc["transition"]["added"], paths)
        self.assertEqual(doc["transition"]["before_shape_sha256"], "8f5ab07db7f0c83770e7acce31f75e3ca46a49f605dd67a4b511b2c4f1ba280f")
        self.assertEqual(doc["transition"]["current_shape_sha256"], "115b0d3524b4df37309de70ee4f907b78b5e4de970311af8d2e7260b1ad97612")
        self.assertEqual(R.digest(R.shape_bytes(shape(before))), doc["transition"]["before_shape_sha256"])
        self.assertEqual(R.digest(R.shape_bytes(shape(base))), doc["transition"]["current_shape_sha256"])
        changed_paths = (self.policy_role, "LICENSING.md", ".gitattributes",
                         "README.md", "tools/ci/clang_fs_l0_material_enrollment.json",
                         "tests/clean_generation/CMakeLists.txt",
                         ".github/workflows/clang-fs-l0-configuration.yml")
        current = dict(base)
        for changed in changed_paths:
            changed_path(current,changed)
        result = self.classify(current,before,doc,static_raw=encode(static),require_automatic=True)
        self.assertEqual((result["decision"],result["changed"],result["docs"],result["selected"],result["shape_changed"]),
                         ("PILOT",9,1,8,True))
        self.assertEqual(sorted(row[0] for row in result["roster"] if row[1]=="ENROLLED_TRANSITION"),paths)
        for path in paths:
            self.assertIn([path,"100644","MATERIAL"],doc["rows"])
            only=dict(base);changed_path(only,path)
            self.assertEqual(self.classify(only,base,doc,static_raw=encode(static))["roster"],[[path,"MATERIAL"]])
            missing=dict(current);del missing[path]
            self.rejected("route-shape",lambda:self.classify(missing,before,doc,static_raw=encode(static),require_automatic=True))
            for role in ("OTHER_SELECTED","DOC_ONLY"):
                wrong_role=copy.deepcopy(doc)
                next(row for row in wrong_role["rows"] if row[0]==path)[2]=role
                self.rejected("route-policy",lambda:self.classify(current,before,wrong_role,static_raw=encode(static),require_automatic=True))
            wrong_mode=dict(current);wrong_mode[path]=("100755",current[path][1],current[path][2])
            self.rejected("route-shape",lambda:self.classify(wrong_mode,before,doc,static_raw=encode(static),require_automatic=True))
        missing=dict(current)
        for path in paths:
            del missing[path]
        self.rejected("route-shape",lambda:self.classify(missing,before,doc,static_raw=encode(static),require_automatic=True))
        extra=dict(current)
        extra["tests/unapproved_cancel_model.cpp"]=("100644","blob",M.native("blob",b"unapproved"))
        self.rejected("route-shape",lambda:self.classify(extra,before,doc,static_raw=encode(static),require_automatic=True))
        for path in prior_doc["transition"]["added"]:
            self.assertIn([path,"100644","MATERIAL"],doc["rows"])
        for path in R.AUTOMATIC_SARIF_GATE_INPUTS:
            self.assertIn([path,"100644","GATE_INPUT"],doc["rows"])


    def test_exact_dormant_native_snapshot_combined_source_enrollment_transition(self):
        doc, static = self.historical_native_snapshot_combined()
        base = leaves_for(doc, static)
        prior_doc, prior_static = self.historical_native_cancel_model()
        before = leaves_for(prior_doc, prior_static)
        material = {"tests/test_clean_native_committed_snapshot.cpp",
                 "tests/test_clean_native_snapshot_journal_producer.cpp"}
        other = {".github/workflows/p0-cfapi-snapshot-combined-native.yml",
                 "tools/ci/flitz_cfapi_native_snapshot_combined_bootstrap.ps1",
                 "tools/ci/flitz_cfapi_native_snapshot_combined_driver.ps1",
                 "tools/ci/flitz_cfapi_native_snapshot_combined_host.ps1",
                 "tools/ci/flitz_cfapi_native_snapshot_combined_vault.ps1"}
        paths = sorted(material | other)
        self.assertEqual(material, {path for path, _ in M.CLEAN_NATIVE_SNAPSHOT_COMBINED_ADDITIONS})
        self.assertEqual(doc["transition"]["added"], paths)
        self.assertEqual(doc["transition"]["before_shape_sha256"], "115b0d3524b4df37309de70ee4f907b78b5e4de970311af8d2e7260b1ad97612")
        self.assertEqual(doc["transition"]["current_shape_sha256"], "7fba2d97be84245bdf52b2a13c942b34fe452309cf54fdcba5eb251c1a6aee85")
        self.assertEqual(R.digest(R.shape_bytes(shape(before))), doc["transition"]["before_shape_sha256"])
        self.assertEqual(R.digest(R.shape_bytes(shape(base))), doc["transition"]["current_shape_sha256"])
        changed_paths = (self.policy_role, "LICENSING.md", ".gitattributes",
                         "README.md", "tools/ci/clang_fs_l0_material_enrollment.json",
                         ".github/workflows/clang-fs-l0-configuration.yml")
        current = dict(base)
        for changed in changed_paths:
            changed_path(current,changed)
        result = self.classify(current,before,doc,static_raw=encode(static),require_automatic=True)
        self.assertEqual((result["decision"],result["changed"],result["docs"],result["selected"],result["shape_changed"]),
                         ("PILOT",13,1,12,True))
        self.assertEqual(sorted(row[0] for row in result["roster"] if row[1]=="ENROLLED_TRANSITION"),paths)
        for path in paths:
            admitted = "MATERIAL" if path in material else "OTHER_SELECTED"
            self.assertIn([path,"100644",admitted],doc["rows"])
            only=dict(base);changed_path(only,path)
            self.assertEqual(self.classify(only,base,doc,static_raw=encode(static))["roster"],[[path,admitted]])
            missing=dict(current);del missing[path]
            self.rejected("route-shape",lambda:self.classify(missing,before,doc,static_raw=encode(static),require_automatic=True))
            for role in (("OTHER_SELECTED","DOC_ONLY") if admitted=="MATERIAL" else ("MATERIAL","DOC_ONLY")):
                wrong_role=copy.deepcopy(doc)
                next(row for row in wrong_role["rows"] if row[0]==path)[2]=role
                self.rejected("route-policy",lambda:self.classify(current,before,wrong_role,static_raw=encode(static),require_automatic=True))
            wrong_mode=dict(current);wrong_mode[path]=("100755",current[path][1],current[path][2])
            self.rejected("route-shape",lambda:self.classify(wrong_mode,before,doc,static_raw=encode(static),require_automatic=True))
        missing=dict(current)
        for path in paths:
            del missing[path]
        self.rejected("route-shape",lambda:self.classify(missing,before,doc,static_raw=encode(static),require_automatic=True))
        extra=dict(current)
        extra["tests/unapproved_combined_snapshot.cpp"]=("100644","blob",M.native("blob",b"unapproved"))
        self.rejected("route-shape",lambda:self.classify(extra,before,doc,static_raw=encode(static),require_automatic=True))
        for path in prior_doc["transition"]["added"]:
            self.assertIn([path,"100644","MATERIAL"],doc["rows"])
        self.assertEqual(prior_static["cmake"], static["cmake"])
        for path in R.AUTOMATIC_SARIF_GATE_INPUTS:
            self.assertIn([path,"100644","GATE_INPUT"],doc["rows"])



    def test_exact_store_provider_driver_documentation_enrollment_transition(self):
        prior_doc, prior_static = self.historical_native_snapshot_combined()
        before = leaves_for(prior_doc, prior_static)
        doc, static = self.historical_store_provider_driver_documentation()
        base = leaves_for(doc, static)
        material = {"include/flitz/commerce/store_provider_owner_model.hpp",
                    "tests/store_provider_owner_model_tests.cpp"}
        doc_path = "docs/STORE_ZERO_FEE_DRIVER_EVIDENCE.md"
        paths = sorted(material | {doc_path})
        self.assertEqual(material, {path for path, _ in M.CLEAN_STORE_PROVIDER_OWNER_ADDITIONS})
        self.assertEqual(doc["transition"]["added"], paths)
        self.assertEqual(doc["transition"]["before_shape_sha256"], "7fba2d97be84245bdf52b2a13c942b34fe452309cf54fdcba5eb251c1a6aee85")
        self.assertEqual(doc["transition"]["current_shape_sha256"], "f0acf6cb1aa716ca76f66b8a4897bd30534426ddcebd8e2955943b0ddf3e822a")
        self.assertEqual(R.digest(R.shape_bytes(shape(before))), doc["transition"]["before_shape_sha256"])
        self.assertEqual(R.digest(R.shape_bytes(shape(base))), doc["transition"]["current_shape_sha256"])
        changed_paths = (self.policy_role, "LICENSING.md", ".gitattributes",
                         "tools/ci/clang_fs_l0_material_enrollment.json",
                         ".github/workflows/clang-fs-l0-configuration.yml",
                         "include/flitz/commerce/store_entitlement_gate.hpp",
                         "tests/store_entitlement_gate_tests.cpp",
                         "tests/store_feature_policy_tests.cpp",
                         "tests/commerce/CMakeLists.txt",
                         "tests/commerce/README.md",
                         "docs/STORE_ENTITLEMENT_READINESS.md")
        current = dict(base)
        for changed in changed_paths:
            changed_path(current, changed)
        result = self.classify(current,before,doc,static_raw=encode(static),require_automatic=True)
        self.assertEqual((result["decision"],result["changed"],result["docs"],result["selected"],result["shape_changed"]),
                         ("PILOT",14,1,13,True))
        self.assertEqual(sorted(row[0] for row in result["roster"] if row[1]=="ENROLLED_TRANSITION"),paths)
        for path in material:
            self.assertIn([path,"100644","MATERIAL"],doc["rows"])
            only = dict(base);changed_path(only,path)
            self.assertEqual(self.classify(only,base,doc,static_raw=encode(static))["roster"],[[path,"MATERIAL"]])
            for role in ("OTHER_SELECTED","DOC_ONLY"):
                wrong_role=copy.deepcopy(doc)
                next(row for row in wrong_role["rows"] if row[0]==path)[2]=role
                self.rejected("route-policy",lambda:self.classify(current,before,wrong_role,static_raw=encode(static),require_automatic=True))
        self.assertIn([doc_path,"100644","DOC_ONLY"],doc["rows"])
        # New documentation is selected above because leaf shape changed.
        # Only later content-only changes use the existing exact documentation route.
        only = dict(base);changed_path(only,doc_path)
        doc_only=self.classify(only,base,doc,static_raw=encode(static))
        self.assertEqual((doc_only["decision"],doc_only["roster"],doc_only["docs"],doc_only["selected"]),
                         ("NOT_SELECTED",[[doc_path,"DOC_ONLY"]],1,0))
        for role in ("MATERIAL","GATE_INPUT"):
            wrong_role=copy.deepcopy(doc)
            next(row for row in wrong_role["rows"] if row[0]==doc_path)[2]=role
            self.rejected("route-policy",lambda:self.classify(current,before,wrong_role,static_raw=encode(static),require_automatic=True))
        for path in paths:
            missing=dict(current);del missing[path]
            self.rejected("route-shape",lambda:self.classify(missing,before,doc,static_raw=encode(static),require_automatic=True))
            wrong_mode=dict(current);wrong_mode[path]=("100755",current[path][1],current[path][2])
            self.rejected("route-shape",lambda:self.classify(wrong_mode,before,doc,static_raw=encode(static),require_automatic=True))
        extra=dict(current)
        extra["docs/unapproved_driver_documentation.md"]=("100644","blob",M.native("blob",b"unapproved"))
        self.rejected("route-shape",lambda:self.classify(extra,before,doc,static_raw=encode(static),require_automatic=True))
        missing_policy=dict(current);missing_policy[self.policy_role]=before[self.policy_role]
        self.rejected("route-transition",lambda:self.classify(missing_policy,before,doc,static_raw=encode(static),require_automatic=True))
        for path in prior_doc["transition"]["added"]:
            role=next(row[2] for row in prior_doc["rows"] if row[0]==path)
            self.assertIn([path,"100644",role],doc["rows"])
        self.assertEqual(prior_static["cmake"], static["cmake"])
        for path in R.AUTOMATIC_SARIF_GATE_INPUTS:
            self.assertIn([path,"100644","GATE_INPUT"],doc["rows"])


    def test_exact_native_caller_token_metadata_enrollment_transition(self):
        prior_doc, prior_static = self.historical_store_provider_driver_documentation()
        before = leaves_for(prior_doc, prior_static)
        doc, static = self.historical_native_caller_token_metadata()
        base = leaves_for(doc, static)
        material = {"tests/test_cfapi_caller_token_metadata.cpp"}
        other = {".github/workflows/p0-cfapi-caller-token-metadata.yml",
                 "tools/ci/flitz_cfapi_caller_token_bootstrap.ps1",
                 "tools/ci/flitz_cfapi_caller_token_driver.ps1",
                 "tools/ci/flitz_cfapi_caller_token_host.ps1",
                 "tools/ci/flitz_cfapi_caller_token_receipt.ps1",
                 "tools/ci/flitz_cfapi_caller_token_vault.ps1"}
        paths = sorted(material | other)
        self.assertEqual(material, {path for path, _ in M.CLEAN_NATIVE_CALLER_TOKEN_METADATA_ADDITIONS})
        self.assertEqual(doc["transition"]["added"], paths)
        self.assertEqual(doc["transition"]["before_shape_sha256"], "f0acf6cb1aa716ca76f66b8a4897bd30534426ddcebd8e2955943b0ddf3e822a")
        self.assertEqual(doc["transition"]["current_shape_sha256"], "01bc0f84edb444590f59c719f93cfb634e6e3db309793f1f16c1e2eae983dfb8")
        self.assertEqual(R.digest(R.shape_bytes(shape(before))), doc["transition"]["before_shape_sha256"])
        self.assertEqual(R.digest(R.shape_bytes(shape(base))), doc["transition"]["current_shape_sha256"])
        changed_paths = (self.policy_role, "LICENSING.md", ".gitattributes",
                         "tools/ci/clang_fs_l0_material_enrollment.json",
                         ".github/workflows/clang-fs-l0-configuration.yml",
                         "tools/ci/clang_fs_l0_material.py",
                         "tools/ci/clang_fs_l0_material_current.py",
                         "tools/ci/test_clang_fs_l0_material.py")
        current = dict(base)
        for changed in changed_paths:
            changed_path(current, changed)
        result = self.classify(current,before,doc,static_raw=encode(static),require_automatic=True)
        self.assertEqual((result["decision"],result["changed"],result["docs"],result["selected"],result["shape_changed"]),
                         ("PILOT",15,0,15,True))
        self.assertEqual(sorted(row[0] for row in result["roster"] if row[1]=="ENROLLED_TRANSITION"),paths)
        for path in paths:
            admitted = "MATERIAL" if path in material else "OTHER_SELECTED"
            self.assertIn([path,"100644",admitted],doc["rows"])
            only = dict(base);changed_path(only,path)
            self.assertEqual(self.classify(only,base,doc,static_raw=encode(static))["roster"],[[path,admitted]])
            for role in (("OTHER_SELECTED","DOC_ONLY") if admitted=="MATERIAL" else ("MATERIAL","DOC_ONLY")):
                wrong_role=copy.deepcopy(doc)
                next(row for row in wrong_role["rows"] if row[0]==path)[2]=role
                self.rejected("route-policy",lambda:self.classify(current,before,wrong_role,static_raw=encode(static),require_automatic=True))
            missing=dict(current);del missing[path]
            self.rejected("route-shape",lambda:self.classify(missing,before,doc,static_raw=encode(static),require_automatic=True))
            wrong_mode=dict(current);wrong_mode[path]=("100755",current[path][1],current[path][2])
            self.rejected("route-shape",lambda:self.classify(wrong_mode,before,doc,static_raw=encode(static),require_automatic=True))
        missing=dict(current)
        for path in paths:
            del missing[path]
        self.rejected("route-shape",lambda:self.classify(missing,before,doc,static_raw=encode(static),require_automatic=True))
        extra=dict(current)
        extra["tests/unapproved_caller_token_metadata.cpp"]=("100644","blob",M.native("blob",b"unapproved"))
        self.rejected("route-shape",lambda:self.classify(extra,before,doc,static_raw=encode(static),require_automatic=True))
        missing_policy=dict(current);missing_policy[self.policy_role]=before[self.policy_role]
        self.rejected("route-transition",lambda:self.classify(missing_policy,before,doc,static_raw=encode(static),require_automatic=True))
        for path in prior_doc["transition"]["added"]:
            role=next(row[2] for row in prior_doc["rows"] if row[0]==path)
            self.assertIn([path,"100644",role],doc["rows"])
        self.assertEqual(prior_static["cmake"], static["cmake"])
        for path in R.AUTOMATIC_SARIF_GATE_INPUTS:
            self.assertIn([path,"100644","GATE_INPUT"],doc["rows"])



    def test_exact_clean_product_windows_cli_enrollment_transition(self):
        prior_doc, prior_static = self.historical_native_caller_token_metadata()
        before = leaves_for(prior_doc, prior_static)
        doc, static = self.historical_clean_product_windows_cli()
        base = leaves_for(doc, static)
        path = "clean_product/windows_file_cli.cpp"
        cmake = "clean_product/CMakeLists.txt"
        self.assertEqual({path}, {name for name, _ in M.CLEAN_PRODUCT_WINDOWS_CLI_ADDITIONS})
        self.assertEqual(doc["transition"]["added"], [path])
        self.assertEqual(doc["transition"]["before_shape_sha256"], "01bc0f84edb444590f59c719f93cfb634e6e3db309793f1f16c1e2eae983dfb8")
        self.assertEqual(doc["transition"]["current_shape_sha256"], "aa3bb77885c012fb5f7081ee52c88cccd9ee6182b6d32cfa4a341bec744d59f5")
        self.assertEqual(R.digest(R.shape_bytes(shape(before))), doc["transition"]["before_shape_sha256"])
        self.assertEqual(R.digest(R.shape_bytes(shape(base))), doc["transition"]["current_shape_sha256"])
        changed_paths = (self.policy_role, "LICENSING.md", ".gitattributes",
                         "tools/ci/clang_fs_l0_material_enrollment.json",
                         ".github/workflows/clang-fs-l0-configuration.yml",
                         "tools/ci/clang_fs_l0_material.py",
                         "tools/ci/clang_fs_l0_material_current.py",
                         "tools/ci/test_clang_fs_l0_material.py", cmake)
        current = dict(base)
        for changed in changed_paths:
            changed_path(current, changed)
        result = self.classify(current,before,doc,static_raw=encode(static),require_automatic=True)
        self.assertEqual((result["decision"],result["changed"],result["docs"],result["selected"],result["shape_changed"]),
                         ("PILOT",10,0,10,True))
        self.assertEqual(sorted(row[0] for row in result["roster"] if row[1]=="ENROLLED_TRANSITION"),[path])
        for role in (path,cmake):
            self.assertIn([role,"100644","MATERIAL"],doc["rows"])
            only = dict(base); changed_path(only, role)
            self.assertEqual(self.classify(only,base,doc,static_raw=encode(static))["roster"],[[role,"MATERIAL"]])
            for bad_role in ("OTHER_SELECTED","DOC_ONLY"):
                wrong_role=copy.deepcopy(doc)
                next(row for row in wrong_role["rows"] if row[0]==role)[2]=bad_role
                self.rejected("route-policy",lambda:self.classify(current,before,wrong_role,static_raw=encode(static),require_automatic=True))
        missing=dict(current);del missing[path]
        self.rejected("route-shape",lambda:self.classify(missing,before,doc,static_raw=encode(static),require_automatic=True))
        wrong_mode=dict(current);wrong_mode[path]=("100755",current[path][1],current[path][2])
        self.rejected("route-shape",lambda:self.classify(wrong_mode,before,doc,static_raw=encode(static),require_automatic=True))
        extra=dict(current)
        extra["clean_product/unapproved_windows_cli.cpp"]=("100644","blob",M.native("blob",b"unapproved"))
        self.rejected("route-shape",lambda:self.classify(extra,before,doc,static_raw=encode(static),require_automatic=True))
        missing_policy=dict(current);missing_policy[self.policy_role]=before[self.policy_role]
        self.rejected("route-transition",lambda:self.classify(missing_policy,before,doc,static_raw=encode(static),require_automatic=True))
        for prior_path in prior_doc["transition"]["added"]:
            role=next(row[2] for row in prior_doc["rows"] if row[0]==prior_path)
            self.assertIn([prior_path,"100644",role],doc["rows"])
        self.assertEqual(prior_static["cmake"], static["cmake"])
        for gate_path in R.AUTOMATIC_SARIF_GATE_INPUTS:
            self.assertIn([gate_path,"100644","GATE_INPUT"],doc["rows"])



    def test_exact_dormant_clean_product_windows_compile_only_enrollment_transition(self):
        prior_doc, prior_static = self.historical_clean_product_windows_cli()
        before = leaves_for(prior_doc, prior_static)
        doc, static = self.historical_dormant_clean_product_windows_compile_only()
        base = leaves_for(doc, static)
        path = ".github/workflows/flitz-clean-win32-compile-only.yml"
        self.assertEqual(doc["transition"]["added"], [path])
        self.assertEqual(doc["transition"]["before_shape_sha256"], "aa3bb77885c012fb5f7081ee52c88cccd9ee6182b6d32cfa4a341bec744d59f5")
        self.assertEqual(doc["transition"]["current_shape_sha256"], "d52f47d07d0d973da94695f6b8244292c4385c22e22ee362323f5c7204094b77")
        self.assertEqual(R.digest(R.shape_bytes(shape(before))), doc["transition"]["before_shape_sha256"])
        self.assertEqual(R.digest(R.shape_bytes(shape(base))), doc["transition"]["current_shape_sha256"])
        self.assertEqual(static, prior_static)
        current = dict(base)
        for changed in (self.policy_role,"LICENSING.md",".gitattributes"):
            changed_path(current, changed)
        result = self.classify(current,before,doc,static_raw=encode(static),require_automatic=True)
        self.assertEqual((result["decision"],result["changed"],result["docs"],result["selected"],result["shape_changed"]),
                         ("PILOT",4,0,4,True))
        self.assertEqual(sorted(row[0] for row in result["roster"] if row[1]=="ENROLLED_TRANSITION"),[path])
        self.assertIn([path,"100644","OTHER_SELECTED"],doc["rows"])
        only = dict(base); changed_path(only, path)
        self.assertEqual(self.classify(only,base,doc,static_raw=encode(static))["roster"],[[path,"OTHER_SELECTED"]])
        for bad_role in ("DOC_ONLY","MATERIAL","GATE_INPUT"):
            wrong_role=copy.deepcopy(doc)
            next(row for row in wrong_role["rows"] if row[0]==path)[2]=bad_role
            self.rejected("route-policy",lambda:self.classify(current,before,wrong_role,static_raw=encode(static),require_automatic=True))
        missing=dict(current);del missing[path]
        self.rejected("route-shape",lambda:self.classify(missing,before,doc,static_raw=encode(static),require_automatic=True))
        wrong_mode=dict(current);wrong_mode[path]=("100755",current[path][1],current[path][2])
        self.rejected("route-shape",lambda:self.classify(wrong_mode,before,doc,static_raw=encode(static),require_automatic=True))
        extra=dict(current);extra[".github/workflows/unapproved_compile_only.yml"]=("100644","blob",M.native("blob",b"unapproved"))
        self.rejected("route-shape",lambda:self.classify(extra,before,doc,static_raw=encode(static),require_automatic=True))
        missing_policy=dict(current);missing_policy[self.policy_role]=before[self.policy_role]
        self.rejected("route-transition",lambda:self.classify(missing_policy,before,doc,static_raw=encode(static),require_automatic=True))
        for prior_path in prior_doc["transition"]["added"]:
            role=next(row[2] for row in prior_doc["rows"] if row[0]==prior_path)
            self.assertIn([prior_path,"100644",role],doc["rows"])
        for gate_path in R.AUTOMATIC_SARIF_GATE_INPUTS:
            self.assertIn([gate_path,"100644","GATE_INPUT"],doc["rows"])


    def test_exact_native_cancel_fixture_enrollment_transition(self):
        prior_doc, prior_static = self.historical_dormant_clean_product_windows_compile_only()
        before = leaves_for(prior_doc, prior_static)
        doc, static = self.historical_native_cancel_fixture()
        base = leaves_for(doc, static)
        paths = sorted(path for path, _ in M.CLEAN_NATIVE_CANCEL_FIXTURE_ADDITIONS)
        self.assertEqual(paths, [
            "src/clean_native_cancel_fixture_protocol.hpp",
            "src/clean_native_cancel_fixture_win32.hpp",
            "tests/test_clean_native_cancel_fixture_protocol.cpp",
            "tests/test_clean_native_cancel_fixture_win32.cpp",
        ])
        self.assertEqual(doc["transition"]["added"], paths)
        self.assertEqual(doc["transition"]["before_shape_sha256"], "d52f47d07d0d973da94695f6b8244292c4385c22e22ee362323f5c7204094b77")
        self.assertEqual(doc["transition"]["current_shape_sha256"], "cd28d35e9def41cb3de5e50223dc514a0715306a3e451bc03718e12114102b13")
        self.assertEqual(R.digest(R.shape_bytes(shape(before))), doc["transition"]["before_shape_sha256"])
        self.assertEqual(R.digest(R.shape_bytes(shape(base))), doc["transition"]["current_shape_sha256"])
        self.assertEqual(prior_static["schema"], "flitz-fs-clang-l0-material-enrollment-v39")
        self.assertEqual(static["schema"], "flitz-fs-clang-l0-material-enrollment-v40")
        self.assertEqual(prior_static["cmake"], static["cmake"])
        self.assertEqual(len(static["material"])-len(prior_static["material"]),4)
        self.assertEqual(len(static["conventional"])-len(prior_static["conventional"]),4)
        cmake = "tests/clean_generation/CMakeLists.txt"
        current = dict(base)
        for changed in (self.policy_role, "LICENSING.md", ".gitattributes",
            "README.md", "tools/ci/clang_fs_l0_material_enrollment.json",
            ".github/workflows/clang-fs-l0-configuration.yml", "tools/ci/clang_fs_l0_material.py",
            "tools/ci/clang_fs_l0_material_current.py", "tools/ci/test_clang_fs_l0_material.py", cmake):
            changed_path(current,changed)
        result = self.classify(current,before,doc,static_raw=encode(static),require_automatic=True)
        self.assertEqual((result["decision"],result["changed"],result["docs"],result["selected"],result["shape_changed"]),
                         ("PILOT",14,1,13,True))
        self.assertEqual(sorted(row[0] for row in result["roster"] if row[1]=="ENROLLED_TRANSITION"),paths)
        for path in paths+[cmake]:
            self.assertIn([path,"100644","MATERIAL"],doc["rows"])
            only = dict(base); changed_path(only, path)
            self.assertEqual(self.classify(only,base,doc,static_raw=encode(static))["roster"],[[path,"MATERIAL"]])
            for bad_role in ("DOC_ONLY","OTHER_SELECTED","GATE_INPUT"):
                wrong_role=copy.deepcopy(doc)
                next(row for row in wrong_role["rows"] if row[0]==path)[2]=bad_role
                self.rejected("route-policy",lambda:self.classify(current,before,wrong_role,static_raw=encode(static),require_automatic=True))
        for path in paths:
            missing=dict(current);del missing[path]
            self.rejected("route-shape",lambda:self.classify(missing,before,doc,static_raw=encode(static),require_automatic=True))
            wrong_mode=dict(current);wrong_mode[path]=("100755",current[path][1],current[path][2])
            self.rejected("route-shape",lambda:self.classify(wrong_mode,before,doc,static_raw=encode(static),require_automatic=True))
        extra=dict(current);extra["tests/unapproved_native_cancel_fixture.cpp"]=("100644","blob",M.native("blob",b"unapproved"))
        self.rejected("route-shape",lambda:self.classify(extra,before,doc,static_raw=encode(static),require_automatic=True))
        missing_policy=dict(current);missing_policy[self.policy_role]=before[self.policy_role]
        self.rejected("route-transition",lambda:self.classify(missing_policy,before,doc,static_raw=encode(static),require_automatic=True))
        self.assertIn([".github/workflows/flitz-clean-win32-compile-only.yml","100644","OTHER_SELECTED"],doc["rows"])
        for gate_path in R.AUTOMATIC_SARIF_GATE_INPUTS:
            self.assertIn([gate_path,"100644","GATE_INPUT"],doc["rows"])


    def test_exact_common_completed_producer_inert_source_enrollment_transition(self):
        doc, static = self.historical_common_completed_producer()
        base = leaves_for(doc, static)
        prior_doc, prior_static = self.historical_native_cancel_fixture()
        before = leaves_for(prior_doc, prior_static)
        paths = [
            "tools/ci/flitz_completed_producer_projection.py",
            "tools/ci/test_flitz_completed_producer_projection.py",
        ]
        self.assertEqual(doc["transition"]["added"], paths)
        self.assertEqual(doc["transition"]["before_shape_sha256"], "cd28d35e9def41cb3de5e50223dc514a0715306a3e451bc03718e12114102b13")
        self.assertEqual(doc["transition"]["current_shape_sha256"], "02ec1d56789cecf7a58356697f46deef363588ddbab68fcdb4f21f8228d870bf")
        self.assertEqual(R.digest(R.shape_bytes(shape(before))), doc["transition"]["before_shape_sha256"])
        self.assertEqual(R.digest(R.shape_bytes(shape(base))), doc["transition"]["current_shape_sha256"])
        self.assertEqual(static, prior_static)
        current = dict(base)
        for changed in (self.policy_role, "LICENSING.md", ".gitattributes"):
            changed_path(current, changed)
        result = self.classify(current,before,doc,static_raw=encode(static),require_automatic=True)
        self.assertEqual((result["decision"],result["changed"],result["docs"],result["selected"],result["shape_changed"]),
                         ("PILOT",5,0,5,True))
        self.assertEqual(sorted(row[0] for row in result["roster"] if row[1]=="ENROLLED_TRANSITION"),paths)
        for path in paths:
            self.assertIn([path,"100644","OTHER_SELECTED"],doc["rows"])
            only = dict(base); changed_path(only, path)
            self.assertEqual(self.classify(only,base,doc,static_raw=encode(static))["roster"],[[path,"OTHER_SELECTED"]])
            for bad_role in ("DOC_ONLY","MATERIAL","GATE_INPUT"):
                wrong_role=copy.deepcopy(doc)
                next(row for row in wrong_role["rows"] if row[0]==path)[2]=bad_role
                self.rejected("route-policy",lambda:self.classify(current,before,wrong_role,static_raw=encode(static),require_automatic=True))
            missing=dict(current);del missing[path]
            self.rejected("route-shape",lambda:self.classify(missing,before,doc,static_raw=encode(static),require_automatic=True))
            wrong_mode=dict(current);wrong_mode[path]=("100755",current[path][1],current[path][2])
            self.rejected("route-shape",lambda:self.classify(wrong_mode,before,doc,static_raw=encode(static),require_automatic=True))
        extra=dict(current);extra["tools/ci/unapproved_projection.py"]=("100644","blob",M.native("blob",b"unapproved"))
        self.rejected("route-shape",lambda:self.classify(extra,before,doc,static_raw=encode(static),require_automatic=True))
        missing_policy=dict(current);missing_policy[self.policy_role]=before[self.policy_role]
        self.rejected("route-transition",lambda:self.classify(missing_policy,before,doc,static_raw=encode(static),require_automatic=True))
        for prior_path in prior_doc["transition"]["added"]:
            role=next(row[2] for row in prior_doc["rows"] if row[0]==prior_path)
            self.assertIn([prior_path,"100644",role],doc["rows"])
        for gate_path in R.AUTOMATIC_SARIF_GATE_INPUTS:
            self.assertIn([gate_path,"100644","GATE_INPUT"],doc["rows"])


    def test_exact_dormant_clean_product_windows_link_stock_metadata_enrollment_transition(self):
        doc, static = self.historical_dormant_md_link_stock()
        base = leaves_for(doc, static)
        prior_doc, prior_static = self.historical_common_completed_producer()
        before = leaves_for(prior_doc, prior_static)
        paths = [".github/workflows/flitz-clean-win32-link-stock-metadata.yml"]
        self.assertEqual(doc["transition"]["added"], paths)
        self.assertEqual(doc["transition"]["before_shape_sha256"], "02ec1d56789cecf7a58356697f46deef363588ddbab68fcdb4f21f8228d870bf")
        self.assertEqual(doc["transition"]["current_shape_sha256"], "a9c1e54600252d0b6c06fd0a2400d3d969ef96b91f5d7aa7f602844c6973121e")
        self.assertEqual(R.digest(R.shape_bytes(shape(before))), doc["transition"]["before_shape_sha256"])
        self.assertEqual(R.digest(R.shape_bytes(shape(base))), doc["transition"]["current_shape_sha256"])
        self.assertEqual(static, prior_static)
        current = dict(base)
        for changed in (self.policy_role, "LICENSING.md", ".gitattributes"):
            changed_path(current, changed)
        result = self.classify(current,before,doc,static_raw=encode(static),require_automatic=True)
        self.assertEqual((result["decision"],result["changed"],result["docs"],result["selected"],result["shape_changed"]),
                         ("PILOT",4,0,4,True))
        self.assertEqual(sorted(row[0] for row in result["roster"] if row[1]=="ENROLLED_TRANSITION"),paths)
        for path in paths:
            self.assertIn([path,"100644","OTHER_SELECTED"],doc["rows"])
            only = dict(base); changed_path(only, path)
            self.assertEqual(self.classify(only,base,doc,static_raw=encode(static))["roster"],[[path,"OTHER_SELECTED"]])
            for bad_role in ("DOC_ONLY","MATERIAL","GATE_INPUT"):
                wrong_role=copy.deepcopy(doc)
                next(row for row in wrong_role["rows"] if row[0]==path)[2]=bad_role
                self.rejected("route-policy",lambda:self.classify(current,before,wrong_role,static_raw=encode(static),require_automatic=True))
            missing=dict(current);del missing[path]
            self.rejected("route-shape",lambda:self.classify(missing,before,doc,static_raw=encode(static),require_automatic=True))
            wrong_mode=dict(current);wrong_mode[path]=("100755",current[path][1],current[path][2])
            self.rejected("route-shape",lambda:self.classify(wrong_mode,before,doc,static_raw=encode(static),require_automatic=True))
        extra=dict(current);extra[".github/workflows/unapproved_link_stock_metadata.yml"]=("100644","blob",M.native("blob",b"unapproved"))
        self.rejected("route-shape",lambda:self.classify(extra,before,doc,static_raw=encode(static),require_automatic=True))
        missing_policy=dict(current);missing_policy[self.policy_role]=before[self.policy_role]
        self.rejected("route-transition",lambda:self.classify(missing_policy,before,doc,static_raw=encode(static),require_automatic=True))
        for prior_path in prior_doc["transition"]["added"]:
            role=next(row[2] for row in prior_doc["rows"] if row[0]==prior_path)
            self.assertIn([prior_path,"100644",role],doc["rows"])
        for gate_path in R.AUTOMATIC_SARIF_GATE_INPUTS:
            self.assertIn([gate_path,"100644","GATE_INPUT"],doc["rows"])


    def test_exact_dormant_clean_product_windows_link_only_enrollment_transition(self):
        doc, static = self.historical_dormant_clean_win32_link_only()
        base = leaves_for(doc, static)
        prior_doc, prior_static = self.historical_dormant_md_link_stock()
        before = leaves_for(prior_doc, prior_static)
        paths = ['.github/workflows/flitz-clean-win32-link-only.yml', 'tools/ci/flitz_clean_win32_link_only.ps1']
        self.assertEqual(doc["transition"]["added"], paths)
        self.assertEqual(doc["transition"]["before_shape_sha256"], "a9c1e54600252d0b6c06fd0a2400d3d969ef96b91f5d7aa7f602844c6973121e")
        self.assertEqual(doc["transition"]["current_shape_sha256"], "049b96dfaac9bbe9e9baa823951f4b43a1fcc0eeb2ac6f9bc442435042763fb4")
        self.assertEqual(R.digest(R.shape_bytes(shape(before))), doc["transition"]["before_shape_sha256"])
        self.assertEqual(R.digest(R.shape_bytes(shape(base))), doc["transition"]["current_shape_sha256"])
        self.assertEqual(static, prior_static)
        current = dict(base)
        for changed in (self.policy_role, "LICENSING.md", ".gitattributes"):
            changed_path(current, changed)
        result = self.classify(current,before,doc,static_raw=encode(static),require_automatic=True)
        self.assertEqual((result["decision"],result["changed"],result["docs"],result["selected"],result["shape_changed"]),
                         ("PILOT",5,0,5,True))
        self.assertEqual(sorted(row[0] for row in result["roster"] if row[1]=="ENROLLED_TRANSITION"),paths)
        for path in paths:
            self.assertIn([path,"100644","OTHER_SELECTED"],doc["rows"])
            only = dict(base); changed_path(only, path)
            self.assertEqual(self.classify(only,base,doc,static_raw=encode(static))["roster"],[[path,"OTHER_SELECTED"]])
            for bad_role in ("DOC_ONLY","MATERIAL","GATE_INPUT"):
                wrong_role=copy.deepcopy(doc)
                next(row for row in wrong_role["rows"] if row[0]==path)[2]=bad_role
                self.rejected("route-policy",lambda:self.classify(current,before,wrong_role,static_raw=encode(static),require_automatic=True))
            missing=dict(current);del missing[path]
            self.rejected("route-shape",lambda:self.classify(missing,before,doc,static_raw=encode(static),require_automatic=True))
            wrong_mode=dict(current);wrong_mode[path]=("100755",current[path][1],current[path][2])
            self.rejected("route-shape",lambda:self.classify(wrong_mode,before,doc,static_raw=encode(static),require_automatic=True))
        extra=dict(current);extra[".github/workflows/unapproved_link_only.yml"]=("100644","blob",M.native("blob",b"unapproved"))
        self.rejected("route-shape",lambda:self.classify(extra,before,doc,static_raw=encode(static),require_automatic=True))
        missing_policy=dict(current);missing_policy[self.policy_role]=before[self.policy_role]
        self.rejected("route-transition",lambda:self.classify(missing_policy,before,doc,static_raw=encode(static),require_automatic=True))
        for prior_path in prior_doc["transition"]["added"]:
            role=next(row[2] for row in prior_doc["rows"] if row[0]==prior_path)
            self.assertIn([prior_path,"100644",role],doc["rows"])
        for gate_path in R.AUTOMATIC_SARIF_GATE_INPUTS:
            self.assertIn([gate_path,"100644","GATE_INPUT"],doc["rows"])


    def test_exact_advisory_heavy_shadow_enrollment_transition(self):
        doc, static = self.historical_advisory_heavy_shadow()
        base = leaves_for(doc, static)
        prior_doc, prior_static = self.historical_dormant_clean_win32_link_only()
        before = leaves_for(prior_doc, prior_static)
        paths = ['tools/ci/flitz_fs_heavy_trigger_shadow.py', 'tools/ci/flitz_fs_heavy_trigger_shadow_probe.py', 'tools/ci/test_flitz_fs_heavy_trigger_shadow.py', 'tools/ci/test_flitz_fs_heavy_trigger_shadow_probe.py']
        self.assertEqual(doc["transition"]["added"], paths)
        self.assertEqual(doc["transition"]["before_shape_sha256"], "049b96dfaac9bbe9e9baa823951f4b43a1fcc0eeb2ac6f9bc442435042763fb4")
        self.assertEqual(doc["transition"]["current_shape_sha256"], "2a8f494d53321bec7a6d9a9bcd10ad056dd6aa2400acb117f682d866c6dada8a")
        self.assertEqual(R.digest(R.shape_bytes(shape(before))), doc["transition"]["before_shape_sha256"])
        self.assertEqual(R.digest(R.shape_bytes(shape(base))), doc["transition"]["current_shape_sha256"])
        self.assertEqual(static, prior_static)
        current = dict(base)
        for changed in (self.policy_role,"LICENSING.md",".gitattributes",".github/workflows/source-evidence.yml"):
            changed_path(current, changed)
        result = self.classify(current,before,doc,static_raw=encode(static),require_automatic=True)
        self.assertEqual((result["decision"],result["changed"],result["docs"],result["selected"],result["shape_changed"]),
                         ("PILOT",8,0,8,True))
        self.assertEqual(sorted(row[0] for row in result["roster"] if row[1]=="ENROLLED_TRANSITION"),paths)
        for path in paths:
            self.assertIn([path,"100644","OTHER_SELECTED"],doc["rows"])
            only = dict(base); changed_path(only, path)
            self.assertEqual(self.classify(only,base,doc,static_raw=encode(static))["roster"],[[path,"OTHER_SELECTED"]])
            for bad_role in ("DOC_ONLY","MATERIAL","GATE_INPUT"):
                wrong_role=copy.deepcopy(doc)
                next(row for row in wrong_role["rows"] if row[0]==path)[2]=bad_role
                self.rejected("route-policy",lambda:self.classify(current,before,wrong_role,static_raw=encode(static),require_automatic=True))
            missing=dict(current);del missing[path]
            self.rejected("route-shape",lambda:self.classify(missing,before,doc,static_raw=encode(static),require_automatic=True))
            wrong_mode=dict(current);wrong_mode[path]=("100755",current[path][1],current[path][2])
            self.rejected("route-shape",lambda:self.classify(wrong_mode,before,doc,static_raw=encode(static),require_automatic=True))
        extra=dict(current);extra["tools/ci/unapproved_heavy_shadow.py"]=("100644","blob",M.native("blob",b"unapproved"))
        self.rejected("route-shape",lambda:self.classify(extra,before,doc,static_raw=encode(static),require_automatic=True))
        missing_policy=dict(current);missing_policy[self.policy_role]=before[self.policy_role]
        self.rejected("route-transition",lambda:self.classify(missing_policy,before,doc,static_raw=encode(static),require_automatic=True))
        for prior_path in prior_doc["transition"]["added"]:
            role=next(row[2] for row in prior_doc["rows"] if row[0]==prior_path)
            self.assertIn([prior_path,"100644",role],doc["rows"])
        for gate_path in R.AUTOMATIC_SARIF_GATE_INPUTS:
            self.assertIn([gate_path,"100644","GATE_INPUT"],doc["rows"])


    def test_exact_clean_product_p1_runtime_models_enrollment_transition(self):
        doc, static = self.historical_p1_runtime_models()
        base = leaves_for(doc, static)
        prior_doc, prior_static = self.historical_advisory_heavy_shadow()
        before = leaves_for(prior_doc, prior_static)
        paths = sorted(path for path, _ in M.CLEAN_PRODUCT_P1_RUNTIME_MODELS_ADDITIONS)
        self.assertEqual(paths, ["clean_product/directory_roster_model.hpp","clean_product/directory_roster_model_tests.cpp","clean_product/p1_fixed18_owner_model.hpp","clean_product/p1_fixed18_owner_model_tests.cpp"])
        self.assertEqual(doc["transition"]["added"], paths)
        self.assertEqual(doc["transition"]["before_shape_sha256"], "2a8f494d53321bec7a6d9a9bcd10ad056dd6aa2400acb117f682d866c6dada8a")
        self.assertEqual(doc["transition"]["current_shape_sha256"], "bf98ca465469c39bd5433aad5ace32b826fef0acfc54a80d289ac01ddffd15c5")
        self.assertEqual(R.digest(R.shape_bytes(shape(before))), doc["transition"]["before_shape_sha256"])
        self.assertEqual(R.digest(R.shape_bytes(shape(base))), doc["transition"]["current_shape_sha256"])
        changed_paths = (self.policy_role, "LICENSING.md", ".gitattributes",
                         "tools/ci/clang_fs_l0_material_enrollment.json",
                         ".github/workflows/clang-fs-l0-configuration.yml",
                         "tools/ci/clang_fs_l0_material.py",
                         "tools/ci/clang_fs_l0_material_current.py",
                         "tools/ci/test_clang_fs_l0_material.py",
                         "clean_product/CMakeLists.txt", "clean_product/windows_file_cli.cpp")
        current = dict(base)
        for changed in changed_paths:
            changed_path(current, changed)
        result = self.classify(current,before,doc,static_raw=encode(static),require_automatic=True)
        self.assertEqual((result["decision"],result["changed"],result["docs"],result["selected"],result["shape_changed"]),
                         ("PILOT",14,0,14,True))
        self.assertEqual(sorted(row[0] for row in result["roster"] if row[1]=="ENROLLED_TRANSITION"),paths)
        for path in paths:
            self.assertIn([path,"100644","MATERIAL"],doc["rows"])
            only = dict(base); changed_path(only, path)
            self.assertEqual(self.classify(only,base,doc,static_raw=encode(static))["roster"],[[path,"MATERIAL"]])
            for bad_role in ("DOC_ONLY","OTHER_SELECTED","GATE_INPUT"):
                wrong_role=copy.deepcopy(doc)
                next(row for row in wrong_role["rows"] if row[0]==path)[2]=bad_role
                self.rejected("route-policy",lambda:self.classify(current,before,wrong_role,static_raw=encode(static),require_automatic=True))
            missing=dict(current);del missing[path]
            self.rejected("route-shape",lambda:self.classify(missing,before,doc,static_raw=encode(static),require_automatic=True))
            wrong_mode=dict(current);wrong_mode[path]=("100755",current[path][1],current[path][2])
            self.rejected("route-shape",lambda:self.classify(wrong_mode,before,doc,static_raw=encode(static),require_automatic=True))
        extra=dict(current);extra["clean_product/unapproved_p1_runtime_model.cpp"]=("100644","blob",M.native("blob",b"unapproved"))
        self.rejected("route-shape",lambda:self.classify(extra,before,doc,static_raw=encode(static),require_automatic=True))
        missing_policy=dict(current);missing_policy[self.policy_role]=before[self.policy_role]
        self.rejected("route-transition",lambda:self.classify(missing_policy,before,doc,static_raw=encode(static),require_automatic=True))
        for prior_path in prior_doc["transition"]["added"]:
            role=next(row[2] for row in prior_doc["rows"] if prior_path==row[0])
            self.assertIn([prior_path,"100644",role],doc["rows"])
        for gate_path in R.AUTOMATIC_SARIF_GATE_INPUTS:
            self.assertIn([gate_path,"100644","GATE_INPUT"],doc["rows"])


    def test_exact_clean_common_cpu_block_enrollment_transition(self):
        doc, static = self.historical_common_cpu_block()
        base = leaves_for(doc, static)
        def content_change(*paths):
            current = dict(base)
            for path in paths:
                changed_path(current, path)
            return current
        prior_doc, prior_static = self.historical_p1_runtime_models()
        before = leaves_for(prior_doc, prior_static)
        material = {path for path, _ in M.CLEAN_COMMON_CPU_BLOCK_ADDITIONS}
        readme = "research/common_cpu_block/README.md"
        paths = sorted(material | {readme})
        self.assertEqual(paths, [
            "research/common_cpu_block/CMakeLists.txt",
            "research/common_cpu_block/README.md",
            "research/common_cpu_block/block_codec_v1.cpp",
            "research/common_cpu_block/block_codec_v1.hpp",
            "research/common_cpu_block/block_codec_v1_fast_nomatch.hpp",
            "research/common_cpu_block/block_codec_v1_fast_nomatch_tests.cpp",
            "research/common_cpu_block/block_codec_v1_public_consumer.cpp",
            "research/common_cpu_block/block_codec_v1_test_fixtures.hpp",
            "research/common_cpu_block/block_codec_v1_tests.cpp",
            "research/common_cpu_block/block_codec_v1_wire.hpp",
            "research/decimal_lane/adaptive_context/adaptive_context_frame.hpp",
            "research/decimal_lane/adaptive_context/adaptive_context_oracle.hpp",
            "research/decimal_lane/adaptive_context/adaptive_context_reference.hpp",
            "research/decimal_lane/adaptive_context/phrase_dependency_profile.hpp",
            "research/decimal_lane/context_rank/context_rank_frame.hpp",
            "research/decimal_lane/context_rank/context_rank_frame_oracle.hpp",
            "research/decimal_lane/context_rank/context_rank_oracle.hpp",
            "research/decimal_lane/context_rank/context_rank_reference.hpp",
            "research/decimal_lane/context_rank/cr_jl_oracle.hpp",
            "research/decimal_lane/context_rank/cr_jl_reference.hpp",
            "research/decimal_lane/context_rank/cr_jl_types.hpp",
            "research/decimal_lane/context_rank/cr_joint_literal_frame.hpp",
            "research/decimal_lane/context_rank/cr_joint_literal_frame_oracle.hpp",
            "research/decimal_lane/context_rank/cr_joint_residual_frame.hpp",
            "research/decimal_lane/context_rank/cr_joint_residual_frame_oracle.hpp",
            "research/decimal_lane/context_rank/cr_joint_residual_oracle.hpp",
            "research/decimal_lane/context_rank/cr_joint_residual_reference.hpp",
            "research/decimal_lane/context_rank/cr_joint_schedule_frame.hpp",
            "research/decimal_lane/context_rank/cr_joint_schedule_frame_oracle.hpp",
            "research/decimal_lane/context_rank/cr_joint_schedule_oracle.hpp",
            "research/decimal_lane/context_rank/cr_joint_schedule_reference.hpp",
            "research/decimal_lane/context_rank/cr_joint_tail_frame.hpp",
            "research/decimal_lane/context_rank/cr_joint_tail_frame_oracle.hpp",
            "research/decimal_lane/context_rank/cr_jt_oracle.hpp",
            "research/decimal_lane/context_rank/cr_jt_reference.hpp",
            "research/decimal_lane/context_rank/cr_jt_types.hpp",
            "research/private_app_cpu/owned_clean_phrase/owned_phrase_primitives.hpp",
            "research/private_app_cpu/owned_clean_phrase/owned_v2_sha256.hpp",
            "research/private_app_cpu/owned_clean_phrase/owned_wire_primitives.hpp",
        ])
        self.assertEqual(doc["transition"]["added"], paths)
        self.assertEqual(doc["transition"]["before_shape_sha256"], "bf98ca465469c39bd5433aad5ace32b826fef0acfc54a80d289ac01ddffd15c5")
        self.assertEqual(doc["transition"]["current_shape_sha256"], "82f4a9a1861b8f33d28eca251faed1bc480ff6a746f346294738af26f4e3b0b5")
        self.assertEqual(R.digest(R.shape_bytes(shape(before))), doc["transition"]["before_shape_sha256"])
        self.assertEqual(R.digest(R.shape_bytes(shape(base))), doc["transition"]["current_shape_sha256"])
        changed_paths = (self.policy_role, "LICENSING.md", ".gitattributes",
                         "tools/ci/clang_fs_l0_material_enrollment.json",
                         ".github/workflows/clang-fs-l0-configuration.yml",
                         "tools/ci/clang_fs_l0_material.py",
                         "tools/ci/clang_fs_l0_material_current.py",
                         "tools/ci/test_clang_fs_l0_material.py",
                         "tools/ci/test_clang_public_push_route.py")
        current = content_change(*changed_paths)
        result = self.classify(current,before,doc,static_raw=encode(static),require_automatic=True)
        self.assertEqual((result["decision"],result["changed"],result["docs"],result["selected"],result["shape_changed"]),
                         ("PILOT",48,0,48,True))
        self.assertEqual(sorted(row[0] for row in result["roster"] if row[1]=="ENROLLED_TRANSITION"),paths)
        for path in paths:
            role = "OTHER_SELECTED" if path == readme else "MATERIAL"
            self.assertIn([path,"100644",role],doc["rows"])
            self.assertEqual(self.classify(content_change(path),base,doc,static_raw=encode(static))["roster"],[[path,role]])
            for bad_role in ("DOC_ONLY","MATERIAL" if path == readme else "OTHER_SELECTED","GATE_INPUT"):
                wrong_role=copy.deepcopy(doc)
                next(row for row in wrong_role["rows"] if row[0]==path)[2]=bad_role
                self.rejected("route-policy",lambda:self.classify(current,before,wrong_role,static_raw=encode(static),require_automatic=True))
            missing=dict(current);del missing[path]
            self.rejected("route-shape",lambda:self.classify(missing,before,doc,static_raw=encode(static),require_automatic=True))
            wrong_mode=dict(current);wrong_mode[path]=("100755",current[path][1],current[path][2])
            self.rejected("route-shape",lambda:self.classify(wrong_mode,before,doc,static_raw=encode(static),require_automatic=True))
        extra=dict(current);extra["research/common_cpu_block/unapproved_shared_model.cpp"]=("100644","blob",M.native("blob",b"unapproved"))
        self.rejected("route-shape",lambda:self.classify(extra,before,doc,static_raw=encode(static),require_automatic=True))
        missing_policy=dict(current);missing_policy[self.policy_role]=before[self.policy_role]
        self.rejected("route-transition",lambda:self.classify(missing_policy,before,doc,static_raw=encode(static),require_automatic=True))
        for prior_path in prior_doc["transition"]["added"]:
            role=next(row[2] for row in prior_doc["rows"] if row[0]==prior_path)
            self.assertIn([prior_path,"100644",role],doc["rows"])
        for gate_path in R.AUTOMATIC_SARIF_GATE_INPUTS:
            self.assertIn([gate_path,"100644","GATE_INPUT"],doc["rows"])


    def test_exact_common_wack_source_enrollment_transition(self):
        doc, static = self.historical_wack()
        base = leaves_for(doc, static)
        def content_change(*paths):
            current = dict(base)
            for path in paths:
                changed_path(current, path)
            return current
        prior_doc, prior_static = self.historical_common_cpu_block()
        before = leaves_for(prior_doc, prior_static)
        roles = {
            "docs/STORE_WACK_READINESS.md": "DOC_ONLY",
            "tools/ci/flitz_store_wack_metadata.ps1": "OTHER_SELECTED",
            "tools/ci/flitz_store_wack_preflight.py": "OTHER_SELECTED",
            "tools/ci/test_flitz_store_wack_preflight.py": "OTHER_SELECTED",
        }
        paths = sorted(roles)
        self.assertEqual(doc["transition"]["added"],paths)
        self.assertEqual(doc["transition"]["before_shape_sha256"],"82f4a9a1861b8f33d28eca251faed1bc480ff6a746f346294738af26f4e3b0b5")
        self.assertEqual(doc["transition"]["current_shape_sha256"],"811152f32ea97a0f6bb411a509e0744bef650886047ad188235dccc513dbbded")
        self.assertEqual(R.digest(R.shape_bytes(shape(before))),doc["transition"]["before_shape_sha256"])
        self.assertEqual(R.digest(R.shape_bytes(shape(base))),doc["transition"]["current_shape_sha256"])
        changed_paths = (self.policy_role,"LICENSING.md",".gitattributes",
                         ".github/workflows/clang-fs-l0-configuration.yml",
                         "tools/ci/test_clang_public_push_route.py","tools/ci/test_clang_public_push_gate.py")
        current = content_change(*changed_paths)
        result = self.classify(current,before,doc,static_raw=encode(static),require_automatic=True)
        self.assertEqual((result["decision"],result["changed"],result["docs"],result["selected"],result["shape_changed"]),
                         ("PILOT",10,0,10,True))
        self.assertEqual(sorted(row[0] for row in result["roster"] if row[1]=="ENROLLED_TRANSITION"),paths)
        for path, role in roles.items():
            self.assertIn([path,"100644",role],doc["rows"])
            result = self.classify(content_change(path),base,doc,static_raw=encode(static))
            self.assertEqual(result["roster"],[[path,role]])
            self.assertEqual(result["decision"],"NOT_SELECTED" if role=="DOC_ONLY" else "PILOT")
            refused = ("MATERIAL","GATE_INPUT") if role=="DOC_ONLY" else ("MATERIAL","GATE_INPUT","DOC_ONLY")
            for bad_role in refused:
                wrong_role=copy.deepcopy(doc)
                next(row for row in wrong_role["rows"] if row[0]==path)[2]=bad_role
                self.rejected("route-policy",lambda:self.classify(current,before,wrong_role,static_raw=encode(static),require_automatic=True))
            missing=dict(current);del missing[path]
            self.rejected("route-shape",lambda:self.classify(missing,before,doc,static_raw=encode(static),require_automatic=True))
            wrong_mode=dict(current);wrong_mode[path]=("100755",current[path][1],current[path][2])
            self.rejected("route-shape",lambda:self.classify(wrong_mode,before,doc,static_raw=encode(static),require_automatic=True))
        extra=dict(current);extra["tools/ci/flitz_store_wack_unreviewed.py"]=("100644","blob",M.native("blob",b"unapproved"))
        self.rejected("route-shape",lambda:self.classify(extra,before,doc,static_raw=encode(static),require_automatic=True))
        missing_policy=dict(current);missing_policy[self.policy_role]=before[self.policy_role]
        self.rejected("route-transition",lambda:self.classify(missing_policy,before,doc,static_raw=encode(static),require_automatic=True))
        for gate_path in R.AUTOMATIC_SARIF_GATE_INPUTS:
            self.assertIn([gate_path,"100644","GATE_INPUT"],doc["rows"])


    def test_exact_clean_fs_fixed16_grouping_enrollment_transition(self):
        doc, static = self.historical_fixed16_grouping()
        base = leaves_for(doc, static)
        def content_change(*paths):
            current = dict(base)
            for path in paths:
                changed_path(current, path)
            return current
        prior_doc, prior_static = self.historical_wack()
        before = leaves_for(prior_doc, prior_static)
        material = {path for path, _ in M.CLEAN_FS_FIXED16_GROUPING_ADDITIONS}
        readme = "research/fs_page_grouping/README.md"
        paths = sorted(material | {readme})
        self.assertEqual(paths, [
            "research/fs_page_grouping/CMakeLists.txt",
            "research/fs_page_grouping/README.md",
            "research/fs_page_grouping/fixed16_grouping_r0.hpp",
            "research/fs_page_grouping/fixed16_grouping_r0_tests.cpp",
        ])
        self.assertEqual(doc["transition"]["added"],paths)
        self.assertEqual(doc["transition"]["before_shape_sha256"],"811152f32ea97a0f6bb411a509e0744bef650886047ad188235dccc513dbbded")
        self.assertEqual(doc["transition"]["current_shape_sha256"],"52bcfb6679d9b4397237ddc0ee27f9e82f8900ecdceba2fbc6e531a19aaae16f")
        self.assertEqual(R.digest(R.shape_bytes(shape(before))),doc["transition"]["before_shape_sha256"])
        self.assertEqual(R.digest(R.shape_bytes(shape(base))),doc["transition"]["current_shape_sha256"])
        changed_paths = (self.policy_role, "LICENSING.md", ".gitattributes",
                         "tools/ci/clang_fs_l0_material_enrollment.json",
                         ".github/workflows/clang-fs-l0-configuration.yml",
                         "tools/ci/clang_fs_l0_material.py",
                         "tools/ci/clang_fs_l0_material_current.py",
                         "tools/ci/test_clang_fs_l0_material.py",
                         "tools/ci/test_clang_public_push_route.py")
        current = content_change(*changed_paths)
        result = self.classify(current,before,doc,static_raw=encode(static),require_automatic=True)
        self.assertEqual((result["decision"],result["changed"],result["docs"],result["selected"],result["shape_changed"]),
                         ("PILOT",13,0,13,True))
        self.assertEqual(sorted(row[0] for row in result["roster"] if row[1]=="ENROLLED_TRANSITION"),paths)
        for path in paths:
            role = "OTHER_SELECTED" if path == readme else "MATERIAL"
            self.assertIn([path,"100644",role],doc["rows"])
            self.assertEqual(self.classify(content_change(path),base,doc,static_raw=encode(static))["roster"],[[path,role]])
            for bad_role in ("DOC_ONLY","MATERIAL" if path == readme else "OTHER_SELECTED","GATE_INPUT"):
                wrong_role=copy.deepcopy(doc)
                next(row for row in wrong_role["rows"] if row[0]==path)[2]=bad_role
                self.rejected("route-policy",lambda:self.classify(current,before,wrong_role,static_raw=encode(static),require_automatic=True))
            missing=dict(current);del missing[path]
            self.rejected("route-shape",lambda:self.classify(missing,before,doc,static_raw=encode(static),require_automatic=True))
            wrong_mode=dict(current);wrong_mode[path]=("100755",current[path][1],current[path][2])
            self.rejected("route-shape",lambda:self.classify(wrong_mode,before,doc,static_raw=encode(static),require_automatic=True))
        extra=dict(current);extra["research/fs_page_grouping/unapproved_model.cpp"]=("100644","blob",M.native("blob",b"unapproved"))
        self.rejected("route-shape",lambda:self.classify(extra,before,doc,static_raw=encode(static),require_automatic=True))
        missing_policy=dict(current);missing_policy[self.policy_role]=before[self.policy_role]
        self.rejected("route-transition",lambda:self.classify(missing_policy,before,doc,static_raw=encode(static),require_automatic=True))
        for prior_path in prior_doc["transition"]["added"]:
            role=next(row[2] for row in prior_doc["rows"] if prior_path==row[0])
            self.assertIn([prior_path,"100644",role],doc["rows"])
        for gate_path in R.AUTOMATIC_SARIF_GATE_INPUTS:
            self.assertIn([gate_path,"100644","GATE_INPUT"],doc["rows"])


    def test_exact_common_zizmor_workflow_source_enrollment_transition(self):
        doc, static = self.historical_zizmor()
        base = leaves_for(doc, static)
        def content_change(*paths):
            current = dict(base)
            for path in paths:
                changed_path(current, path)
            return current
        prior_doc, prior_static = self.historical_fixed16_grouping()
        before = leaves_for(prior_doc, prior_static)
        paths = [
            ".github/requirements/requirements-zizmor-linux.txt",
            ".github/workflows/flitz-workflow-security.yml",
            "tools/ci/flitz_zizmor_scope.py",
            "tools/ci/test_flitz_zizmor_scope.py",
        ]
        self.assertEqual(doc["transition"]["added"],paths)
        self.assertEqual(doc["transition"]["before_shape_sha256"],"52bcfb6679d9b4397237ddc0ee27f9e82f8900ecdceba2fbc6e531a19aaae16f")
        self.assertEqual(doc["transition"]["current_shape_sha256"],"8c7ef3e615a9e9a1f5f3bf5aeb36994c2d9eb3591c0b7f4587c6dd79508ca25c")
        self.assertEqual(R.digest(R.shape_bytes(shape(before))),doc["transition"]["before_shape_sha256"])
        self.assertEqual(R.digest(R.shape_bytes(shape(base))),doc["transition"]["current_shape_sha256"])
        changed_paths = (self.policy_role, "LICENSING.md", ".gitattributes",
                         ".github/workflows/clang-fs-l0-configuration.yml",
                         "tools/ci/test_clang_public_push_route.py",
                         "tools/ci/test_clang_public_push_gate.py")
        current = content_change(*changed_paths)
        result = self.classify(current,before,doc,static_raw=encode(static),require_automatic=True)
        self.assertEqual((result["decision"],result["changed"],result["docs"],result["selected"],result["shape_changed"]),
                         ("PILOT",10,0,10,True))
        self.assertEqual(sorted(row[0] for row in result["roster"] if row[1]=="ENROLLED_TRANSITION"),paths)
        for path in paths:
            self.assertIn([path,"100644","OTHER_SELECTED"],doc["rows"])
            result = self.classify(content_change(path),base,doc,static_raw=encode(static))
            self.assertEqual(result["roster"],[[path,"OTHER_SELECTED"]])
            self.assertEqual(result["decision"],"PILOT")
            for bad_role in ("DOC_ONLY","MATERIAL","GATE_INPUT"):
                wrong_role=copy.deepcopy(doc)
                next(row for row in wrong_role["rows"] if row[0]==path)[2]=bad_role
                self.rejected("route-policy",lambda:self.classify(current,before,wrong_role,static_raw=encode(static),require_automatic=True))
            missing=dict(current);del missing[path]
            self.rejected("route-shape",lambda:self.classify(missing,before,doc,static_raw=encode(static),require_automatic=True))
            wrong_mode=dict(current);wrong_mode[path]=("100755",current[path][1],current[path][2])
            self.rejected("route-shape",lambda:self.classify(wrong_mode,before,doc,static_raw=encode(static),require_automatic=True))
        extra=dict(current);extra["tools/ci/flitz_zizmor_unreviewed.py"]=("100644","blob",M.native("blob",b"unapproved"))
        self.rejected("route-shape",lambda:self.classify(extra,before,doc,static_raw=encode(static),require_automatic=True))
        missing_policy=dict(current);missing_policy[self.policy_role]=before[self.policy_role]
        self.rejected("route-transition",lambda:self.classify(missing_policy,before,doc,static_raw=encode(static),require_automatic=True))
        for prior_path in prior_doc["transition"]["added"]:
            role=next(row[2] for row in prior_doc["rows"] if prior_path==row[0])
            self.assertIn([prior_path,"100644",role],doc["rows"])
        for gate_path in R.AUTOMATIC_SARIF_GATE_INPUTS:
            self.assertIn([gate_path,"100644","GATE_INPUT"],doc["rows"])


    def test_exact_clean_product_p1_ready_go_test_enrollment_transition(self):
        doc, static = self.historical_ready_go()
        base = leaves_for(doc, static)
        def content_change(*paths):
            current = dict(base)
            for path in paths:
                changed_path(current, path)
            return current
        prior_doc, prior_static = self.historical_zizmor()
        before = leaves_for(prior_doc, prior_static)
        material = {path for path, _ in M.CLEAN_PRODUCT_P1_READY_GO_TEST_ADDITIONS}
        workflow = ".github/workflows/flitz-clean-win32-ready-go-compile-only.yml"
        paths = sorted(material | {workflow})
        self.assertEqual(paths, [
            ".github/workflows/flitz-clean-win32-ready-go-compile-only.yml",
            "clean_product/p1_ready_go_fixture_paths.hpp",
            "clean_product/p1_ready_go_fixture_paths_tests.cpp",
            "clean_product/p1_ready_go_native_token.hpp",
            "clean_product/windows_file_cli_ready_go_test.cpp",
        ])
        self.assertEqual(doc["transition"]["added"],paths)
        self.assertEqual(doc["transition"]["before_shape_sha256"],"8c7ef3e615a9e9a1f5f3bf5aeb36994c2d9eb3591c0b7f4587c6dd79508ca25c")
        self.assertEqual(doc["transition"]["current_shape_sha256"],"26867c391f41852d16dae795017c2513f3a72eb0616de70ac3b53ac4f784d5bd")
        self.assertEqual(R.digest(R.shape_bytes(shape(before))),doc["transition"]["before_shape_sha256"])
        self.assertEqual(R.digest(R.shape_bytes(shape(base))),doc["transition"]["current_shape_sha256"])
        changed_paths = (self.policy_role, "LICENSING.md", ".gitattributes",
                         "tools/ci/clang_fs_l0_material_enrollment.json",
                         ".github/workflows/clang-fs-l0-configuration.yml",
                         "tools/ci/clang_fs_l0_material.py",
                         "tools/ci/clang_fs_l0_material_current.py",
                         "tools/ci/test_clang_fs_l0_material.py",
                         "tools/ci/test_clang_public_push_route.py")
        current = content_change(*changed_paths)
        result = self.classify(current,before,doc,static_raw=encode(static),require_automatic=True)
        self.assertEqual((result["decision"],result["changed"],result["docs"],result["selected"],result["shape_changed"]),
                         ("PILOT",14,0,14,True))
        self.assertEqual(sorted(row[0] for row in result["roster"] if row[1]=="ENROLLED_TRANSITION"),paths)
        for path in paths:
            role = "OTHER_SELECTED" if path == workflow else "MATERIAL"
            self.assertIn([path,"100644",role],doc["rows"])
            self.assertEqual(self.classify(content_change(path),base,doc,static_raw=encode(static))["roster"],[[path,role]])
            for bad_role in ("DOC_ONLY","MATERIAL" if path == workflow else "OTHER_SELECTED","GATE_INPUT"):
                wrong_role=copy.deepcopy(doc)
                next(row for row in wrong_role["rows"] if row[0]==path)[2]=bad_role
                self.rejected("route-policy",lambda:self.classify(current,before,wrong_role,static_raw=encode(static),require_automatic=True))
            missing=dict(current);del missing[path]
            self.rejected("route-shape",lambda:self.classify(missing,before,doc,static_raw=encode(static),require_automatic=True))
            wrong_mode=dict(current);wrong_mode[path]=("100755",current[path][1],current[path][2])
            self.rejected("route-shape",lambda:self.classify(wrong_mode,before,doc,static_raw=encode(static),require_automatic=True))
        extra=dict(current);extra["clean_product/unapproved_ready_go.cpp"]=("100644","blob",M.native("blob",b"unapproved"))
        self.rejected("route-shape",lambda:self.classify(extra,before,doc,static_raw=encode(static),require_automatic=True))
        missing_policy=dict(current);missing_policy[self.policy_role]=before[self.policy_role]
        self.rejected("route-transition",lambda:self.classify(missing_policy,before,doc,static_raw=encode(static),require_automatic=True))
        for prior_path in prior_doc["transition"]["added"]:
            role=next(row[2] for row in prior_doc["rows"] if prior_path==row[0])
            self.assertIn([prior_path,"100644",role],doc["rows"])
        for gate_path in R.AUTOMATIC_SARIF_GATE_INPUTS:
            self.assertIn([gate_path,"100644","GATE_INPUT"],doc["rows"])


    def test_exact_common_cmake_lint_source_enrollment_transition(self):
        doc, static = self.historical_common_cmake()
        base = leaves_for(doc, static)
        def content_change(*paths):
            current = dict(base)
            for path in paths:
                changed_path(current, path)
            return current
        prior_doc, prior_static = self.historical_ready_go()
        before = leaves_for(prior_doc, prior_static)
        paths = [
            ".github/requirements/requirements-cmake-lint-linux.txt",
            ".github/workflows/flitz-cmake-lint.yml",
            "tools/ci/flitz_cmake_lint_route.py",
            "tools/ci/test_flitz_cmake_lint_route.py",
        ]
        self.assertEqual(doc["transition"]["added"],paths)
        self.assertEqual(doc["transition"]["before_shape_sha256"],"26867c391f41852d16dae795017c2513f3a72eb0616de70ac3b53ac4f784d5bd")
        self.assertEqual(doc["transition"]["current_shape_sha256"],"e57b59542514ced5c10bfe97dd1269e0d891cecc20ffac31c0e18737d8125396")
        self.assertEqual(R.digest(R.shape_bytes(shape(before))),doc["transition"]["before_shape_sha256"])
        self.assertEqual(R.digest(R.shape_bytes(shape(base))),doc["transition"]["current_shape_sha256"])
        changed_paths = (self.policy_role, "LICENSING.md", ".gitattributes",
                         ".github/workflows/clang-fs-l0-configuration.yml",
                         "tools/ci/test_clang_public_push_route.py",
                         "tools/ci/test_clang_public_push_gate.py")
        current = content_change(*changed_paths)
        result = self.classify(current,before,doc,static_raw=encode(static),require_automatic=True)
        self.assertEqual((result["decision"],result["changed"],result["docs"],result["selected"],result["shape_changed"]),
                         ("PILOT",10,0,10,True))
        self.assertEqual(sorted(row[0] for row in result["roster"] if row[1]=="ENROLLED_TRANSITION"),paths)
        for path in paths:
            self.assertIn([path,"100644","OTHER_SELECTED"],doc["rows"])
            result = self.classify(content_change(path),base,doc,static_raw=encode(static))
            self.assertEqual(result["roster"],[[path,"OTHER_SELECTED"]])
            self.assertEqual(result["decision"],"PILOT")
            for bad_role in ("DOC_ONLY","MATERIAL","GATE_INPUT"):
                wrong_role=copy.deepcopy(doc)
                next(row for row in wrong_role["rows"] if row[0]==path)[2]=bad_role
                self.rejected("route-policy",lambda:self.classify(current,before,wrong_role,static_raw=encode(static),require_automatic=True))
            missing=dict(current);del missing[path]
            self.rejected("route-shape",lambda:self.classify(missing,before,doc,static_raw=encode(static),require_automatic=True))
            wrong_mode=dict(current);wrong_mode[path]=("100755",current[path][1],current[path][2])
            self.rejected("route-shape",lambda:self.classify(wrong_mode,before,doc,static_raw=encode(static),require_automatic=True))
        extra=dict(current);extra["tools/ci/flitz_cmake_lint_unreviewed.py"]=("100644","blob",M.native("blob",b"unapproved"))
        self.rejected("route-shape",lambda:self.classify(extra,before,doc,static_raw=encode(static),require_automatic=True))
        missing_policy=dict(current);missing_policy[self.policy_role]=before[self.policy_role]
        self.rejected("route-transition",lambda:self.classify(missing_policy,before,doc,static_raw=encode(static),require_automatic=True))
        for prior_path in prior_doc["transition"]["added"]:
            role=next(row[2] for row in prior_doc["rows"] if prior_path==row[0])
            self.assertIn([prior_path,"100644",role],doc["rows"])
        for gate_path in R.AUTOMATIC_SARIF_GATE_INPUTS:
            self.assertIn([gate_path,"100644","GATE_INPUT"],doc["rows"])


    def test_exact_clean_product_p1_parent_capture_compile_enrollment_transition(self):
        doc, static = self.historical_parent_capture()
        base = leaves_for(doc, static)
        def content_change(*paths):
            current = dict(base)
            for path in paths:
                changed_path(current, path)
            return current
        prior_doc, prior_static = self.historical_common_cmake()
        before = leaves_for(prior_doc, prior_static)
        material = {path for path, _ in M.CLEAN_PRODUCT_P1_PARENT_CAPTURE_COMPILE_ADDITIONS}
        workflow = ".github/workflows/flitz-clean-win32-parent-capture-compile-only.yml"
        paths = sorted(material | {workflow})
        self.assertEqual(paths, [
            ".github/workflows/flitz-clean-win32-parent-capture-compile-only.yml",
            "clean_product/p1_ready_go_capture_lifecycle.hpp",
            "clean_product/p1_ready_go_capture_lifecycle_tests.cpp",
            "clean_product/p1_ready_go_capture_pipe_shape.hpp",
            "clean_product/p1_ready_go_capture_pipe_shape_tests.cpp",
            "clean_product/p1_ready_go_parent_contract.hpp",
            "clean_product/p1_ready_go_parent_contract_tests.cpp",
            "clean_product/p1_ready_go_parent_native_capture.hpp",
            "clean_product/p1_ready_go_parent_native_capture_compile_only.cpp",
            "clean_product/p1_ready_go_parent_native_launch.hpp",
            "clean_product/p1_ready_go_parent_native_launch_compile_only.cpp",
        ])
        self.assertEqual(doc["transition"]["added"],paths)
        self.assertEqual(doc["transition"]["before_shape_sha256"],"e57b59542514ced5c10bfe97dd1269e0d891cecc20ffac31c0e18737d8125396")
        self.assertEqual(doc["transition"]["current_shape_sha256"],"7905cba508497663192ce8fa3e466da8d2ae99134da41590b33d8b780cc95b7e")
        self.assertEqual(R.digest(R.shape_bytes(shape(before))),doc["transition"]["before_shape_sha256"])
        self.assertEqual(R.digest(R.shape_bytes(shape(base))),doc["transition"]["current_shape_sha256"])
        changed_paths = (self.policy_role, "LICENSING.md", ".gitattributes",
                         "tools/ci/clang_fs_l0_material_enrollment.json",
                         ".github/workflows/clang-fs-l0-configuration.yml",
                         "tools/ci/clang_fs_l0_material.py",
                         "tools/ci/clang_fs_l0_material_current.py",
                         "tools/ci/test_clang_fs_l0_material.py",
                         "tools/ci/test_clang_public_push_route.py")
        current = content_change(*changed_paths)
        result = self.classify(current,before,doc,static_raw=encode(static),require_automatic=True)
        self.assertEqual((result["decision"],result["changed"],result["docs"],result["selected"],result["shape_changed"]),
                         ("PILOT",20,0,20,True))
        self.assertEqual(sorted(row[0] for row in result["roster"] if row[1]=="ENROLLED_TRANSITION"),paths)
        for path in paths:
            role = "OTHER_SELECTED" if path == workflow else "MATERIAL"
            self.assertIn([path,"100644",role],doc["rows"])
            self.assertEqual(self.classify(content_change(path),base,doc,static_raw=encode(static))["roster"],[[path,role]])
            for bad_role in ("DOC_ONLY","MATERIAL" if path == workflow else "OTHER_SELECTED","GATE_INPUT"):
                wrong_role=copy.deepcopy(doc)
                next(row for row in wrong_role["rows"] if row[0]==path)[2]=bad_role
                self.rejected("route-policy",lambda:self.classify(current,before,wrong_role,static_raw=encode(static),require_automatic=True))
            missing=dict(current);del missing[path]
            self.rejected("route-shape",lambda:self.classify(missing,before,doc,static_raw=encode(static),require_automatic=True))
            wrong_mode=dict(current);wrong_mode[path]=("100755",current[path][1],current[path][2])
            self.rejected("route-shape",lambda:self.classify(wrong_mode,before,doc,static_raw=encode(static),require_automatic=True))
        extra=dict(current);extra["clean_product/unapproved_parent_capture.cpp"]=("100644","blob",M.native("blob",b"unapproved"))
        self.rejected("route-shape",lambda:self.classify(extra,before,doc,static_raw=encode(static),require_automatic=True))
        missing_policy=dict(current);missing_policy[self.policy_role]=before[self.policy_role]
        self.rejected("route-transition",lambda:self.classify(missing_policy,before,doc,static_raw=encode(static),require_automatic=True))
        for prior_path in prior_doc["transition"]["added"]:
            role=next(row[2] for row in prior_doc["rows"] if prior_path==row[0])
            self.assertIn([prior_path,"100644",role],doc["rows"])
        for gate_path in R.AUTOMATIC_SARIF_GATE_INPUTS:
            self.assertIn([gate_path,"100644","GATE_INPUT"],doc["rows"])


    def test_exact_clean_product_p1_clean_file_ui_fixture_enrollment_transition(self):
        doc, static = self.historical_clean_file_ui()
        base = leaves_for(doc, static)
        def content_change(*paths):
            current = dict(base)
            for path in paths:
                changed_path(current, path)
            return current
        prior_doc, prior_static = self.historical_parent_capture()
        before = leaves_for(prior_doc, prior_static)
        material = {path for path, _ in M.CLEAN_PRODUCT_P1_CLEAN_FILE_UI_FIXTURE_ADDITIONS}
        paths = sorted(material)
        self.assertEqual(paths, [
            "clean_product/p1_clean_file_ui_presenter.hpp",
            "clean_product/p1_clean_file_ui_presenter_tests.cpp",
        ])
        self.assertEqual(doc["transition"]["added"],paths)
        self.assertEqual(doc["transition"]["before_shape_sha256"],"7905cba508497663192ce8fa3e466da8d2ae99134da41590b33d8b780cc95b7e")
        self.assertEqual(doc["transition"]["current_shape_sha256"],"8dea4443a128aab0b4c49468233c0d0e2d44c56c2c007f7f22524da135d804d1")
        self.assertEqual(R.digest(R.shape_bytes(shape(before))),doc["transition"]["before_shape_sha256"])
        self.assertEqual(R.digest(R.shape_bytes(shape(base))),doc["transition"]["current_shape_sha256"])
        changed_paths = (self.policy_role, "LICENSING.md", ".gitattributes",
                         "tools/ci/clang_fs_l0_material_enrollment.json",
                         ".github/workflows/clang-fs-l0-configuration.yml",
                         "tools/ci/clang_fs_l0_material.py",
                         "tools/ci/clang_fs_l0_material_current.py",
                         "tools/ci/test_clang_fs_l0_material.py",
                         "tools/ci/test_clang_public_push_route.py",
                         "clean_product/CMakeLists.txt",
                         ".github/workflows/flitz-security-coverage-receipt.yml")
        current = content_change(*changed_paths)
        result = self.classify(current,before,doc,static_raw=encode(static),require_automatic=True)
        self.assertEqual((result["decision"],result["changed"],result["docs"],result["selected"],result["shape_changed"]),
                         ("PILOT",13,0,13,True))
        self.assertEqual(sorted(row[0] for row in result["roster"] if row[1]=="ENROLLED_TRANSITION"),paths)
        for path in paths:
            role = "MATERIAL"
            self.assertIn([path,"100644",role],doc["rows"])
            self.assertEqual(self.classify(content_change(path),base,doc,static_raw=encode(static))["roster"],[[path,role]])
            for bad_role in ("DOC_ONLY","OTHER_SELECTED","GATE_INPUT"):
                wrong_role=copy.deepcopy(doc)
                next(row for row in wrong_role["rows"] if row[0]==path)[2]=bad_role
                self.rejected("route-policy",lambda:self.classify(current,before,wrong_role,static_raw=encode(static),require_automatic=True))
            missing=dict(current);del missing[path]
            self.rejected("route-shape",lambda:self.classify(missing,before,doc,static_raw=encode(static),require_automatic=True))
            wrong_mode=dict(current);wrong_mode[path]=("100755",current[path][1],current[path][2])
            self.rejected("route-shape",lambda:self.classify(wrong_mode,before,doc,static_raw=encode(static),require_automatic=True))
        extra=dict(current);extra["clean_product/unapproved_clean_file_ui.cpp"]=("100644","blob",M.native("blob",b"unapproved"))
        self.rejected("route-shape",lambda:self.classify(extra,before,doc,static_raw=encode(static),require_automatic=True))
        missing_policy=dict(current);missing_policy[self.policy_role]=before[self.policy_role]
        self.rejected("route-transition",lambda:self.classify(missing_policy,before,doc,static_raw=encode(static),require_automatic=True))
        for prior_path in prior_doc["transition"]["added"]:
            role=next(row[2] for row in prior_doc["rows"] if prior_path==row[0])
            self.assertIn([prior_path,"100644",role],doc["rows"])
        for gate_path in R.AUTOMATIC_SARIF_GATE_INPUTS:
            self.assertIn([gate_path,"100644","GATE_INPUT"],doc["rows"])


    def test_exact_clean_product_p1_clean_file_ui_receipt_bridge_enrollment_transition(self):
        doc, static = self.historical_clean_ui_receipt()
        base = leaves_for(doc, static)
        def content_change(*paths):
            current = dict(base)
            for path in paths:
                changed_path(current, path)
            return current
        prior_doc, prior_static = self.historical_clean_file_ui()
        before = leaves_for(prior_doc, prior_static)
        material = {path for path, _ in M.CLEAN_PRODUCT_P1_CLEAN_FILE_UI_RECEIPT_BRIDGE_ADDITIONS}
        paths = sorted(material)
        self.assertEqual(paths, [
            "clean_product/p1_clean_file_ui_cli_receipt.hpp",
            "clean_product/p1_clean_file_ui_cli_receipt_tests.cpp",
        ])
        self.assertEqual(doc["transition"]["added"],paths)
        self.assertEqual(doc["transition"]["before_shape_sha256"],"8dea4443a128aab0b4c49468233c0d0e2d44c56c2c007f7f22524da135d804d1")
        self.assertEqual(doc["transition"]["current_shape_sha256"],"184fe98e5a39556c1a07c002e28861d3bccfdc90053fc03de3832b97214418c0")
        self.assertEqual(R.digest(R.shape_bytes(shape(before))),doc["transition"]["before_shape_sha256"])
        self.assertEqual(R.digest(R.shape_bytes(shape(base))),doc["transition"]["current_shape_sha256"])
        changed_paths = (self.policy_role, "LICENSING.md", ".gitattributes",
                         "tools/ci/clang_fs_l0_material_enrollment.json",
                         ".github/workflows/clang-fs-l0-configuration.yml",
                         "tools/ci/clang_fs_l0_material.py",
                         "tools/ci/clang_fs_l0_material_current.py",
                         "tools/ci/test_clang_fs_l0_material.py",
                         "tools/ci/test_clang_public_push_route.py",
                         "clean_product/CMakeLists.txt",
                         ".github/workflows/flitz-security-coverage-receipt.yml")
        current = content_change(*changed_paths)
        result = self.classify(current,before,doc,static_raw=encode(static),require_automatic=True)
        self.assertEqual((result["decision"],result["changed"],result["docs"],result["selected"],result["shape_changed"]),
                         ("PILOT",13,0,13,True))
        self.assertEqual(sorted(row[0] for row in result["roster"] if row[1]=="ENROLLED_TRANSITION"),paths)
        for path in paths:
            role = "MATERIAL"
            self.assertIn([path,"100644",role],doc["rows"])
            self.assertEqual(self.classify(content_change(path),base,doc,static_raw=encode(static))["roster"],[[path,role]])
            for bad_role in ("DOC_ONLY","OTHER_SELECTED","GATE_INPUT"):
                wrong_role=copy.deepcopy(doc)
                next(row for row in wrong_role["rows"] if row[0]==path)[2]=bad_role
                self.rejected("route-policy",lambda:self.classify(current,before,wrong_role,static_raw=encode(static),require_automatic=True))
            missing=dict(current);del missing[path]
            self.rejected("route-shape",lambda:self.classify(missing,before,doc,static_raw=encode(static),require_automatic=True))
            wrong_mode=dict(current);wrong_mode[path]=("100755",current[path][1],current[path][2])
            self.rejected("route-shape",lambda:self.classify(wrong_mode,before,doc,static_raw=encode(static),require_automatic=True))
        extra=dict(current);extra["clean_product/unapproved_clean_file_ui_receipt_bridge.cpp"]=("100644","blob",M.native("blob",b"unapproved"))
        self.rejected("route-shape",lambda:self.classify(extra,before,doc,static_raw=encode(static),require_automatic=True))
        missing_policy=dict(current);missing_policy[self.policy_role]=before[self.policy_role]
        self.rejected("route-transition",lambda:self.classify(missing_policy,before,doc,static_raw=encode(static),require_automatic=True))
        for prior_path in prior_doc["transition"]["added"]:
            role=next(row[2] for row in prior_doc["rows"] if prior_path==row[0])
            self.assertIn([prior_path,"100644",role],doc["rows"])
        for gate_path in R.AUTOMATIC_SARIF_GATE_INPUTS:
            self.assertIn([gate_path,"100644","GATE_INPUT"],doc["rows"])


    def test_exact_clean_fs_fixed16_cow_reuse_enrollment_transition(self):
        doc, static = self.historical_fixed16_cow_reuse()
        base = leaves_for(doc, static)
        def content_change(*paths):
            current = dict(base)
            for path in paths:
                changed_path(current, path)
            return current
        prior_doc, prior_static = self.historical_clean_ui_receipt()
        before = leaves_for(prior_doc, prior_static)
        material = {path for path, _ in M.CLEAN_FS_FIXED16_COW_REUSE_ADDITIONS}
        paths = sorted(material)
        self.assertEqual(paths, [
            "research/fs_page_grouping/fixed16_cow_reuse_r0.hpp",
            "research/fs_page_grouping/fixed16_cow_reuse_r0_tests.cpp",
        ])
        self.assertEqual(doc["transition"]["added"],paths)
        self.assertEqual(doc["transition"]["before_shape_sha256"],"184fe98e5a39556c1a07c002e28861d3bccfdc90053fc03de3832b97214418c0")
        self.assertEqual(doc["transition"]["current_shape_sha256"],"565e5e4b36e532c86cb75927478e495592da059ccdb41e8838ba7264e530deeb")
        self.assertEqual(R.digest(R.shape_bytes(shape(before))),doc["transition"]["before_shape_sha256"])
        self.assertEqual(R.digest(R.shape_bytes(shape(base))),doc["transition"]["current_shape_sha256"])
        changed_paths = (self.policy_role, "LICENSING.md", ".gitattributes",
                         "tools/ci/clang_fs_l0_material_enrollment.json",
                         ".github/workflows/clang-fs-l0-configuration.yml",
                         "tools/ci/clang_fs_l0_material.py",
                         "tools/ci/clang_fs_l0_material_current.py",
                         "tools/ci/test_clang_fs_l0_material.py",
                         "tools/ci/test_clang_public_push_route.py",
                         "research/fs_page_grouping/CMakeLists.txt")
        current = content_change(*changed_paths)
        result = self.classify(current,before,doc,static_raw=encode(static),require_automatic=True)
        self.assertEqual((result["decision"],result["changed"],result["docs"],result["selected"],result["shape_changed"]),
                         ("PILOT",12,0,12,True))
        self.assertEqual(sorted(row[0] for row in result["roster"] if row[1]=="ENROLLED_TRANSITION"),paths)
        for path in paths:
            role = "MATERIAL"
            self.assertIn([path,"100644",role],doc["rows"])
            self.assertEqual(self.classify(content_change(path),base,doc,static_raw=encode(static))["roster"],[[path,role]])
            for bad_role in ("DOC_ONLY","OTHER_SELECTED","GATE_INPUT"):
                wrong_role=copy.deepcopy(doc)
                next(row for row in wrong_role["rows"] if row[0]==path)[2]=bad_role
                self.rejected("route-policy",lambda:self.classify(current,before,wrong_role,static_raw=encode(static),require_automatic=True))
            missing=dict(current);del missing[path]
            self.rejected("route-shape",lambda:self.classify(missing,before,doc,static_raw=encode(static),require_automatic=True))
            wrong_mode=dict(current);wrong_mode[path]=("100755",current[path][1],current[path][2])
            self.rejected("route-shape",lambda:self.classify(wrong_mode,before,doc,static_raw=encode(static),require_automatic=True))
        extra=dict(current);extra["research/fs_page_grouping/unapproved_fixed16_cow_reuse.cpp"]=("100644","blob",M.native("blob",b"unapproved"))
        self.rejected("route-shape",lambda:self.classify(extra,before,doc,static_raw=encode(static),require_automatic=True))
        missing_policy=dict(current);missing_policy[self.policy_role]=before[self.policy_role]
        self.rejected("route-transition",lambda:self.classify(missing_policy,before,doc,static_raw=encode(static),require_automatic=True))
        for prior_path in prior_doc["transition"]["added"]:
            role=next(row[2] for row in prior_doc["rows"] if prior_path==row[0])
            self.assertIn([prior_path,"100644",role],doc["rows"])
        for gate_path in R.AUTOMATIC_SARIF_GATE_INPUTS:
            self.assertIn([gate_path,"100644","GATE_INPUT"],doc["rows"])


    def test_exact_clean_product_p1_borrow_no_child_enrollment_transition(self):
        doc, static = self.historical_borrow_no_child()
        base = leaves_for(doc, static)
        def content_change(*paths):
            current = dict(base)
            for path in paths:
                changed_path(current, path)
            return current
        prior_doc, prior_static = self.historical_fixed16_cow_reuse()
        before = leaves_for(prior_doc, prior_static)
        material = {path for path, _ in M.CLEAN_PRODUCT_P1_BORROW_NO_CHILD_ADDITIONS}
        workflow = ".github/workflows/flitz-clean-win32-borrow-no-child-compile-only.yml"
        paths = sorted(material | {workflow})
        self.assertEqual(paths, [
            ".github/workflows/flitz-clean-win32-borrow-no-child-compile-only.yml",
            "clean_product/p1_ready_go_borrow_aware_parent_owners.hpp",
            "clean_product/p1_ready_go_borrow_aware_parent_owners_tests.cpp",
            "clean_product/p1_ready_go_capture_owner_join.hpp",
            "clean_product/p1_ready_go_capture_owner_join_tests.cpp",
            "clean_product/p1_ready_go_native_borrow_no_child_controller.hpp",
            "clean_product/p1_ready_go_native_borrow_no_child_controller_compile_only.cpp",
            "clean_product/p1_ready_go_native_borrow_parent_preparation.hpp",
            "clean_product/p1_ready_go_no_child_retirement.hpp",
            "clean_product/p1_ready_go_no_child_retirement_tests.cpp",
        ])
        self.assertEqual(doc["transition"]["added"],paths)
        self.assertEqual(doc["transition"]["before_shape_sha256"],"565e5e4b36e532c86cb75927478e495592da059ccdb41e8838ba7264e530deeb")
        self.assertEqual(doc["transition"]["current_shape_sha256"],"3fb7d5b1027821c9d25b2123475d42764d26e93bdfdb4629686964e71a2ac424")
        self.assertEqual(R.digest(R.shape_bytes(shape(before))),doc["transition"]["before_shape_sha256"])
        self.assertEqual(R.digest(R.shape_bytes(shape(base))),doc["transition"]["current_shape_sha256"])
        changed_paths = (self.policy_role, "LICENSING.md", ".gitattributes",
                         "tools/ci/clang_fs_l0_material_enrollment.json",
                         ".github/workflows/clang-fs-l0-configuration.yml",
                         "tools/ci/clang_fs_l0_material.py",
                         "tools/ci/clang_fs_l0_material_current.py",
                         "tools/ci/test_clang_fs_l0_material.py",
                         "tools/ci/test_clang_public_push_route.py",
                         ".github/workflows/flitz-security-coverage-receipt.yml",
                         "clean_product/CMakeLists.txt",
                         "clean_product/p1_ready_go_parent_native_capture.hpp")
        current = content_change(*changed_paths)
        result = self.classify(current,before,doc,static_raw=encode(static),require_automatic=True)
        self.assertEqual((result["decision"],result["changed"],result["docs"],result["selected"],result["shape_changed"]),
                         ("PILOT",22,0,22,True))
        self.assertEqual(sorted(row[0] for row in result["roster"] if row[1]=="ENROLLED_TRANSITION"),paths)
        for path in paths:
            role = "OTHER_SELECTED" if path == workflow else "MATERIAL"
            self.assertIn([path,"100644",role],doc["rows"])
            self.assertEqual(self.classify(content_change(path),base,doc,static_raw=encode(static))["roster"],[[path,role]])
            for bad_role in ("DOC_ONLY","MATERIAL" if path == workflow else "OTHER_SELECTED","GATE_INPUT"):
                wrong_role=copy.deepcopy(doc)
                next(row for row in wrong_role["rows"] if row[0]==path)[2]=bad_role
                self.rejected("route-policy",lambda:self.classify(current,before,wrong_role,static_raw=encode(static),require_automatic=True))
            missing=dict(current);del missing[path]
            self.rejected("route-shape",lambda:self.classify(missing,before,doc,static_raw=encode(static),require_automatic=True))
            wrong_mode=dict(current);wrong_mode[path]=("100755",current[path][1],current[path][2])
            self.rejected("route-shape",lambda:self.classify(wrong_mode,before,doc,static_raw=encode(static),require_automatic=True))
        extra=dict(current);extra["clean_product/unapproved_borrow_no_child.cpp"]=("100644","blob",M.native("blob",b"unapproved"))
        self.rejected("route-shape",lambda:self.classify(extra,before,doc,static_raw=encode(static),require_automatic=True))
        missing_policy=dict(current);missing_policy[self.policy_role]=before[self.policy_role]
        self.rejected("route-transition",lambda:self.classify(missing_policy,before,doc,static_raw=encode(static),require_automatic=True))
        for prior_path in prior_doc["transition"]["added"]:
            role=next(row[2] for row in prior_doc["rows"] if prior_path==row[0])
            self.assertIn([prior_path,"100644",role],doc["rows"])
        for gate_path in R.AUTOMATIC_SARIF_GATE_INPUTS:
            self.assertIn([gate_path,"100644","GATE_INPUT"],doc["rows"])



    def test_exact_clean_product_p1_file_confirmation_enrollment_transition(self):
        doc, static = self.historical_file_confirmation_v50_before_ruff()
        base = leaves_for(doc, static)
        def content_change(*paths):
            current = dict(base)
            for path in paths:
                changed_path(current, path)
            return current
        prior_doc, prior_static = self.historical_borrow_no_child()
        before = leaves_for(prior_doc, prior_static)
        material = {path for path, _ in M.CLEAN_PRODUCT_P1_FILE_CONFIRMATION_ADDITIONS}
        paths = sorted(material)
        self.assertEqual(paths, [
            "clean_product/p1_clean_file_ui_independent_confirmation.hpp",
            "clean_product/p1_clean_file_ui_independent_confirmation_tests.cpp",
        ])
        self.assertEqual(doc["transition"]["added"],paths)
        self.assertEqual(doc["transition"]["before_shape_sha256"],"3fb7d5b1027821c9d25b2123475d42764d26e93bdfdb4629686964e71a2ac424")
        self.assertEqual(doc["transition"]["current_shape_sha256"],"ed540e6c4e103027d5c2260d0c3d83e5f948fbb149ff4624bbe67313d6c8b4c8")
        self.assertEqual(R.digest(R.shape_bytes(shape(before))),doc["transition"]["before_shape_sha256"])
        self.assertEqual(R.digest(R.shape_bytes(shape(base))),doc["transition"]["current_shape_sha256"])
        changed_paths = (self.policy_role, "LICENSING.md", ".gitattributes",
                         "tools/ci/clang_fs_l0_material_enrollment.json",
                         ".github/workflows/clang-fs-l0-configuration.yml",
                         "tools/ci/clang_fs_l0_material.py",
                         "tools/ci/clang_fs_l0_material_current.py",
                         "tools/ci/test_clang_fs_l0_material.py",
                         "tools/ci/test_clang_public_push_route.py",
                         ".github/workflows/flitz-security-coverage-receipt.yml",
                         "clean_product/CMakeLists.txt",
                         "clean_product/p1_clean_file_ui_cli_receipt.hpp")
        current = content_change(*changed_paths)
        result = self.classify(current,before,doc,static_raw=encode(static),require_automatic=True)
        self.assertEqual((result["decision"],result["changed"],result["docs"],result["selected"],result["shape_changed"]),
                         ("PILOT",14,0,14,True))
        self.assertEqual(sorted(row[0] for row in result["roster"] if row[1]=="ENROLLED_TRANSITION"),paths)
        for path in paths:
            role = "MATERIAL"
            self.assertIn([path,"100644",role],doc["rows"])
            self.assertEqual(self.classify(content_change(path),base,doc,static_raw=encode(static))["roster"],[[path,role]])
            for bad_role in ("DOC_ONLY","OTHER_SELECTED","GATE_INPUT"):
                wrong_role=copy.deepcopy(doc)
                next(row for row in wrong_role["rows"] if row[0]==path)[2]=bad_role
                self.rejected("route-policy",lambda:self.classify(current,before,wrong_role,static_raw=encode(static),require_automatic=True))
            missing=dict(current);del missing[path]
            self.rejected("route-shape",lambda:self.classify(missing,before,doc,static_raw=encode(static),require_automatic=True))
            wrong_mode=dict(current);wrong_mode[path]=("100755",current[path][1],current[path][2])
            self.rejected("route-shape",lambda:self.classify(wrong_mode,before,doc,static_raw=encode(static),require_automatic=True))
        extra=dict(current);extra["clean_product/unapproved_file_confirmation.cpp"]=("100644","blob",M.native("blob",b"unapproved"))
        self.rejected("route-shape",lambda:self.classify(extra,before,doc,static_raw=encode(static),require_automatic=True))
        missing_policy=dict(current);missing_policy[self.policy_role]=before[self.policy_role]
        self.rejected("route-transition",lambda:self.classify(missing_policy,before,doc,static_raw=encode(static),require_automatic=True))
        self.assertIn(["clean_product/p1_clean_file_ui_cli_receipt.hpp","100644","MATERIAL"],doc["rows"])
        self.assertEqual(self.classify(content_change("clean_product/p1_clean_file_ui_cli_receipt.hpp"),base,doc,static_raw=encode(static))["roster"],[["clean_product/p1_clean_file_ui_cli_receipt.hpp","MATERIAL"]])
        for prior_path in prior_doc["transition"]["added"]:
            role=next(row[2] for row in prior_doc["rows"] if prior_path==row[0])
            self.assertIn([prior_path,"100644",role],doc["rows"])
        for gate_path in R.AUTOMATIC_SARIF_GATE_INPUTS:
            self.assertIn([gate_path,"100644","GATE_INPUT"],doc["rows"])


    def test_exact_common_ruff_dormant_source_enrollment_transition(self):
        doc, static = self.historical_common_ruff_v51()
        base = leaves_for(doc, static)
        def content_change(*paths):
            current = dict(base)
            for path in paths:
                changed_path(current, path)
            return current
        prior_doc, prior_static = self.historical_file_confirmation_v50_before_ruff()
        before = leaves_for(prior_doc, prior_static)
        paths = [
            '.github/requirements/requirements-ruff-linux.txt',
            '.github/workflows/flitz-ruff.yml',
            '.ruff.toml',
            'tools/ci/flitz_ruff_route.py',
            'tools/ci/test_flitz_ruff_route.py',
        ]
        self.assertEqual(doc["transition"]["added"],paths)
        self.assertEqual(doc["transition"]["before_shape_sha256"],"ed540e6c4e103027d5c2260d0c3d83e5f948fbb149ff4624bbe67313d6c8b4c8")
        self.assertEqual(doc["transition"]["current_shape_sha256"],"8a6c27bbcb34273673b021af09bce193796e2a663f15969ec27720209b99bbc5")
        self.assertEqual(R.digest(R.shape_bytes(shape(before))),doc["transition"]["before_shape_sha256"])
        self.assertEqual(R.digest(R.shape_bytes(shape(base))),doc["transition"]["current_shape_sha256"])
        changed_paths = (self.policy_role, "LICENSING.md", ".gitattributes",
                         ".github/workflows/clang-fs-l0-configuration.yml",
                         "tools/ci/test_clang_public_push_route.py",
                         "tools/ci/test_clang_public_push_gate.py",
                         "clean_product/CMakeLists.txt",
                         ".github/workflows/flitz-security-coverage-receipt.yml",
                         "tools/ci/test_clang_fs_l0_profile.py")
        current = content_change(*changed_paths)
        result = self.classify(current,before,doc,static_raw=encode(static),require_automatic=True)
        self.assertEqual((result["decision"],result["changed"],result["docs"],result["selected"],result["shape_changed"]),
                         ("PILOT",14,0,14,True))
        self.assertEqual(sorted(row[0] for row in result["roster"] if row[1]=="ENROLLED_TRANSITION"),paths)
        for role, expected in (
                ("clean_product/CMakeLists.txt", "MATERIAL"),
                (".github/workflows/flitz-security-coverage-receipt.yml", "OTHER_SELECTED"),
                ("tools/ci/test_clang_fs_l0_profile.py", "GATE_INPUT")):
            self.assertIn([role,"100644",expected],doc["rows"])
            self.assertIn([role,expected],result["roster"])
        for path in paths:
            self.assertIn([path,"100644","OTHER_SELECTED"],doc["rows"])
            result = self.classify(content_change(path),base,doc,static_raw=encode(static))
            self.assertEqual(result["roster"],[[path,"OTHER_SELECTED"]])
            self.assertEqual(result["decision"],"PILOT")
            for bad_role in ("DOC_ONLY","MATERIAL","GATE_INPUT"):
                wrong_role=copy.deepcopy(doc)
                next(row for row in wrong_role["rows"] if row[0]==path)[2]=bad_role
                self.rejected("route-policy",lambda:self.classify(current,before,wrong_role,static_raw=encode(static),require_automatic=True))
            missing=dict(current);del missing[path]
            self.rejected("route-shape",lambda:self.classify(missing,before,doc,static_raw=encode(static),require_automatic=True))
            wrong_mode=dict(current);wrong_mode[path]=("100755",current[path][1],current[path][2])
            self.rejected("route-shape",lambda:self.classify(wrong_mode,before,doc,static_raw=encode(static),require_automatic=True))
        extra=dict(current);extra["tools/ci/flitz_ruff_unreviewed.py"]=("100644","blob",M.native("blob",b"unapproved"))
        self.rejected("route-shape",lambda:self.classify(extra,before,doc,static_raw=encode(static),require_automatic=True))
        missing_policy=dict(current);missing_policy[self.policy_role]=before[self.policy_role]
        self.rejected("route-transition",lambda:self.classify(missing_policy,before,doc,static_raw=encode(static),require_automatic=True))
        for prior_path in prior_doc["transition"]["added"]:
            role=next(row[2] for row in prior_doc["rows"] if prior_path==row[0])
            self.assertIn([prior_path,"100644",role],doc["rows"])
        for gate_path in R.AUTOMATIC_SARIF_GATE_INPUTS:
            self.assertIn([gate_path,"100644","GATE_INPUT"],doc["rows"])



    def test_exact_workload_plan_v65_other_transition(self):
        path = 'docs/WORKLOAD_QUALIFICATION_PLAN.md'
        prior_doc, prior_static = self.historical_workload_plan_v64()
        before = leaves_for(prior_doc, prior_static)
        current = leaves_for(self.doc, self.static)
        self.assertEqual(self.doc["transition"]["added"], [path])
        self.assertEqual(self.doc["transition"]["before_shape_sha256"], 'b5a452931883ac64060621b826a74f76552db1fd4398157b32caac93f0c8e7aa')
        self.assertEqual(self.doc["transition"]["current_shape_sha256"], '9293d03ddc3b7e8ad1f8404bb8d4a31c51a771d87bc5071b75295adfa5e7c677')
        self.assertEqual(R.digest(R.shape_bytes(shape(before))), 'b5a452931883ac64060621b826a74f76552db1fd4398157b32caac93f0c8e7aa')
        self.assertEqual(R.digest(R.shape_bytes(shape(current))), '9293d03ddc3b7e8ad1f8404bb8d4a31c51a771d87bc5071b75295adfa5e7c677')
        self.assertEqual(self.static, prior_static)
        changed_path(current, self.policy_role)
        result = self.classify(current, before, self.doc, static_raw=encode(self.static),
                               require_automatic=True)
        self.assertEqual((result["decision"], result["changed"], result["docs"],
                          result["selected"], result["shape_changed"]), ("PILOT", 2, 0, 2, True))
        self.assertIn([path, "ENROLLED_TRANSITION"], result["roster"])
        missing_transition = copy.deepcopy(self.doc)
        missing_transition["transition"]["before_shape_sha256"] = "0" * 64
        self.rejected("route-transition", lambda: self.classify(current, before, missing_transition,
                                                                 static_raw=encode(self.static)))
        missing_diff = self.policy_role.encode("ascii") + b"\0"
        self.rejected("changed-exact", lambda: self.classify(current, before, self.doc,
                                                               static_raw=encode(self.static), changed=missing_diff))
        extra = dict(current)
        extra["docs/UNENROLLED_WORKLOAD_QUALIFICATION_PLAN.md"] = ("100644", "blob", M.native("blob", b"unapproved"))
        self.rejected("route-shape", lambda: self.classify(extra, before, self.doc,
                                                             static_raw=encode(self.static)))
        wrong = copy.deepcopy(self.doc)
        next(row for row in wrong["rows"] if row[0] == path)[2] = "MATERIAL"
        self.rejected("route-policy", lambda: self.classify(current, before, wrong,
                                                              static_raw=encode(self.static)))

    def test_exact_grouped_mixed_v64_material_transition(self):
        doc, static = self.historical_workload_plan_v64()
        path = 'tests/test_grouped_mixed1024_continuity_r2.cpp'
        prior_doc, prior_static = self.historical_grouped_mixed_v63()
        before = leaves_for(prior_doc, prior_static)
        current = leaves_for(doc, static)
        self.assertEqual(doc["transition"]["added"], [path])
        self.assertEqual(doc["transition"]["before_shape_sha256"],
                         R.digest(R.shape_bytes(shape(before))))
        self.assertEqual(doc["transition"]["current_shape_sha256"],
                         R.digest(R.shape_bytes(shape(current))))
        self.assertIn([path, "100644", "MATERIAL"], doc["rows"])
        for changed in ("CMakeLists.txt", self.policy_role):
            changed_path(current, changed)
        result = self.classify(current, before, doc, static_raw=encode(static), require_automatic=True)
        self.assertEqual((result["decision"], result["changed"], result["docs"],
                          result["selected"], result["shape_changed"]), ("PILOT", 3, 0, 3, True))
        self.assertIn([path, "ENROLLED_TRANSITION"], result["roster"])
        missing = dict(current)
        del missing[path]
        self.rejected("route-shape", lambda: self.classify(missing, before, doc, static_raw=encode(static)))
        wrong_mode = dict(current)
        wrong_mode[path] = ("100755", current[path][1], current[path][2])
        self.rejected("route-shape", lambda: self.classify(wrong_mode, before, doc, static_raw=encode(static)))
        wrong_role = copy.deepcopy(doc)
        next(row for row in wrong_role["rows"] if row[0] == path)[2] = "OTHER_SELECTED"
        self.rejected("route-policy", lambda: self.classify(current, before, wrong_role, static_raw=encode(static)))
        extra = dict(current)
        extra["tests/test_grouped_mixed1024_unapproved.cpp"] = ("100644", "blob", M.native("blob", b"unapproved"))
        self.rejected("route-shape", lambda: self.classify(extra, before, doc, static_raw=encode(static)))
        missing_policy = dict(current)
        missing_policy[self.policy_role] = before[self.policy_role]
        self.rejected("route-transition", lambda: self.classify(missing_policy, before, doc, static_raw=encode(static)))

    def test_exact_new17_root_pair_metadata_v63_enrollment_transition(self):
        doc, static = self.historical_grouped_mixed_v63()
        base = leaves_for(doc, static)
        prior_doc, prior_static = self.historical_root_pair_metadata_v62()
        before = leaves_for(prior_doc, prior_static)
        paths = [
            '.github/workflows/flitz-clean-win32-ready-go-root-pair-metadata-r0.yml',
            'tools/ci/flitz_clean_win32_ready_go_root_pair_metadata_actor_r0.ps1',
            'tools/ci/flitz_clean_win32_ready_go_root_pair_real_class_r0.ps1',
            'tools/ci/flitz_clean_win32_ready_go_root_pair_real_class_r0_fixtures.json',
            'tools/ci/test_flitz_clean_win32_ready_go_root_pair_real_class_r0.ps1',
        ]
        self.assertEqual(doc["transition"]["added"], paths)
        self.assertEqual(doc["transition"]["before_shape_sha256"], 'afc763c76fa8d76df04cd5348b11fbdcb9ed804aacaee15f7ac4e595f3ec6f8a')
        self.assertEqual(doc["transition"]["current_shape_sha256"], '1548819b8f24b84ee2a3e377837a803081e5ea774f2afa4b1dba923b622c0681')
        self.assertEqual(R.digest(R.shape_bytes(shape(before))), doc["transition"]["before_shape_sha256"])
        self.assertEqual(R.digest(R.shape_bytes(shape(base))), doc["transition"]["current_shape_sha256"])
        self.assertEqual(static, prior_static)

        def content_change(*roles):
            current = dict(base)
            for path in roles:
                changed_path(current, path)
            return current

        changed_paths = (
            '.gitattributes',
            '.github/workflows/clang-fs-l0-configuration.yml',
            '.github/workflows/clang-known-calibration.yml',
            '.github/workflows/flitz-store-preflight.yml',
            'LICENSING.md',
            'tools/ci/clang_fs_l0_analyzer.py',
            'tools/ci/clang_fs_l0_configure.py',
            'tools/ci/clang_known_calibration.py',
            'tools/ci/clang_public_push_route_policy.json',
            'tools/ci/flitz_full_configured_sarif.py',
            'tools/ci/flitz_store_preflight_hosted.py',
            'tools/ci/test_clang_fs_l0_analyzer.py',
            'tools/ci/test_clang_fs_l0_profile.py',
            'tools/ci/test_clang_known_calibration.py',
            'tools/ci/test_clang_public_push_gate.py',
            'tools/ci/test_clang_public_push_route.py',
        )
        self.assertEqual(len(changed_paths), 16)
        current = content_change(*changed_paths)
        result = self.classify(current, before, doc, static_raw=encode(static), require_automatic=True)
        self.assertEqual((result["decision"], result["changed"], result["docs"], result["selected"], result["shape_changed"]),
                         ("PILOT", 21, 0, 21, True))
        self.assertEqual(sorted(row[0] for row in result["roster"] if row[1] == "ENROLLED_TRANSITION"), paths)
        for path in paths:
            self.assertIn([path, "100644", "OTHER_SELECTED"], doc["rows"])
            self.assertNotIn(path, {row[0] for row in static["material"]})
            result = self.classify(content_change(path), base, doc, static_raw=encode(static))
            self.assertEqual(result["roster"], [[path, "OTHER_SELECTED"]])
            self.assertEqual(result["decision"], "PILOT")
            for bad_role in ("DOC_ONLY", "GATE_INPUT", "MATERIAL"):
                wrong_role = copy.deepcopy(doc)
                next(row for row in wrong_role["rows"] if row[0] == path)[2] = bad_role
                self.rejected("route-policy", lambda: self.classify(current, before, wrong_role, static_raw=encode(static), require_automatic=True))
            missing = dict(current)
            del missing[path]
            self.rejected("route-shape", lambda: self.classify(missing, before, doc, static_raw=encode(static), require_automatic=True))
            wrong_mode = dict(current)
            wrong_mode[path] = ("100755", current[path][1], current[path][2])
            self.rejected("route-shape", lambda: self.classify(wrong_mode, before, doc, static_raw=encode(static), require_automatic=True))
        extra = dict(current)
        extra["tools/ci/flitz_root_pair_metadata_unapproved.py"] = ("100644", "blob", M.native("blob", b"unapproved"))
        self.rejected("route-shape", lambda: self.classify(extra, before, doc, static_raw=encode(static), require_automatic=True))
        missing_policy = dict(current)
        missing_policy[self.policy_role] = before[self.policy_role]
        self.rejected("route-transition", lambda: self.classify(missing_policy, before, doc, static_raw=encode(static), require_automatic=True))
        for prior_path in prior_doc["transition"]["added"]:
            role = next(row[2] for row in prior_doc["rows"] if prior_path == row[0])
            self.assertIn([prior_path, "100644", role], doc["rows"])
        for gate_path in R.AUTOMATIC_SARIF_GATE_INPUTS:
            self.assertIn([gate_path, "100644", "GATE_INPUT"], doc["rows"])

    def test_exact_new17_root_pair_coff_v62_enrollment_transition(self):
        doc, static = self.historical_root_pair_metadata_v62()
        base = leaves_for(doc, static)

        def content_change(*paths):
            current = dict(base)
            for path in paths:
                changed_path(current, path)
            return current

        prior_doc, prior_static = self.historical_new17_gateway_v61()
        before = leaves_for(prior_doc, prior_static)
        material = {path for path, _ in M.CLEAN_PRODUCT_P1_READY_GO_GATEWAY_ENTRY_R0_ADDITIONS}
        self.assertEqual(material, {
            "clean_product/p1_ready_go_native_borrow_gateway_r0_entry_test.cpp",
        })
        other = {
            ".github/workflows/flitz-clean-win32-ready-go-root-pair-coff-r0.yml",
            "tools/ci/flitz_clean_win32_ready_go_root_pair_coff_r0.ps1",
            "tools/ci/flitz_clean_win32_ready_go_root_pair_coff_r0_fixtures.json",
            "tools/ci/test_flitz_clean_win32_ready_go_root_pair_coff_r0.ps1",
        }
        paths = sorted(material | other)
        self.assertEqual(doc["transition"]["added"], paths)
        self.assertEqual(
            doc["transition"]["before_shape_sha256"],
            "e1396fd5dd4ab0b1cb0f15ef85e1e758bccdc0c8a692b1df24867744cf20708a",
        )
        self.assertEqual(
            doc["transition"]["current_shape_sha256"],
            "afc763c76fa8d76df04cd5348b11fbdcb9ed804aacaee15f7ac4e595f3ec6f8a",
        )
        self.assertEqual(R.digest(R.shape_bytes(shape(before))), doc["transition"]["before_shape_sha256"])
        self.assertEqual(R.digest(R.shape_bytes(shape(base))), doc["transition"]["current_shape_sha256"])
        changed_paths = (
            ".gitattributes",
            ".github/workflows/clang-fs-l0-configuration.yml",
            ".github/workflows/clang-known-calibration.yml",
            ".github/workflows/flitz-store-preflight.yml",
            "LICENSING.md",
            "tools/ci/clang_fs_l0_analyzer.py",
            "tools/ci/clang_fs_l0_configure.py",
            "tools/ci/clang_fs_l0_material.py",
            "tools/ci/clang_fs_l0_material_current.py",
            "tools/ci/clang_fs_l0_material_enrollment.json",
            "tools/ci/clang_fs_l0_profile.py",
            "tools/ci/clang_known_calibration.py",
            "tools/ci/clang_public_push_route_policy.json",
            "tools/ci/flitz_full_configured_sarif.py",
            "tools/ci/flitz_selected_sarif.py",
            "tools/ci/flitz_store_preflight_hosted.py",
            "tools/ci/test_clang_fs_l0_analyzer.py",
            "tools/ci/test_clang_fs_l0_material.py",
            "tools/ci/test_clang_fs_l0_profile.py",
            "tools/ci/test_clang_known_calibration.py",
            "tools/ci/test_clang_public_push_gate.py",
            "tools/ci/test_clang_public_push_route.py",
            "tools/ci/test_flitz_full_configured_sarif.py",
        )
        self.assertEqual(len(changed_paths), 23)
        current = content_change(*changed_paths)
        result = self.classify(current, before, doc, static_raw=encode(static), require_automatic=True)
        self.assertEqual(
            (result["decision"], result["changed"], result["docs"], result["selected"], result["shape_changed"]),
            ("PILOT", 28, 0, 28, True),
        )
        self.assertEqual(sorted(row[0] for row in result["roster"] if row[1] == "ENROLLED_TRANSITION"), paths)
        for path in paths:
            role = "MATERIAL" if path in material else "OTHER_SELECTED"
            self.assertIn([path, "100644", role], doc["rows"])
            self.assertEqual(path in {row[0] for row in static["material"]}, path in material)
            result = self.classify(content_change(path), base, doc, static_raw=encode(static))
            self.assertEqual(result["roster"], [[path, role]])
            for bad_role in ("DOC_ONLY", "GATE_INPUT", "OTHER_SELECTED" if path in material else "MATERIAL"):
                wrong_role = copy.deepcopy(doc)
                next(row for row in wrong_role["rows"] if row[0] == path)[2] = bad_role
                self.rejected(
                    "route-policy",
                    lambda wrong_role=wrong_role: self.classify(
                        current, before, wrong_role, static_raw=encode(static), require_automatic=True
                    ),
                )
            missing = dict(current)
            del missing[path]
            self.rejected(
                "route-shape",
                lambda missing=missing: self.classify(
                    missing, before, doc, static_raw=encode(static), require_automatic=True
                ),
            )
            wrong_mode = dict(current)
            wrong_mode[path] = ("100755", current[path][1], current[path][2])
            self.rejected(
                "route-shape",
                lambda wrong_mode=wrong_mode: self.classify(
                    wrong_mode, before, doc, static_raw=encode(static), require_automatic=True
                ),
            )
        extra = dict(current)
        extra["clean_product/p1_ready_go_unapproved_root_pair_coff_r0.hpp"] = ("100644", "blob", M.native("blob", b"unapproved"))
        self.rejected(
            "route-shape", lambda: self.classify(extra, before, doc, static_raw=encode(static), require_automatic=True)
        )
        missing_policy = dict(current)
        missing_policy[self.policy_role] = before[self.policy_role]
        self.rejected(
            "route-transition",
            lambda: self.classify(missing_policy, before, doc, static_raw=encode(static), require_automatic=True),
        )
        for prior_path in prior_doc["transition"]["added"]:
            role = next(row[2] for row in prior_doc["rows"] if prior_path == row[0])
            self.assertIn([prior_path, "100644", role], doc["rows"])
        for gate_path in R.AUTOMATIC_SARIF_GATE_INPUTS:
            self.assertIn([gate_path, "100644", "GATE_INPUT"], doc["rows"])

    def test_exact_new17_gateway_v61_enrollment_transition(self):
        doc, static = self.historical_new17_gateway_v61()
        base = leaves_for(doc, static)

        def content_change(*paths):
            current = dict(base)
            for path in paths:
                changed_path(current, path)
            return current

        prior_doc, prior_static = self.historical_cfapi_failed_completion_v60()
        before = leaves_for(prior_doc, prior_static)
        material = {path for path, _ in M.CLEAN_PRODUCT_P1_READY_GO_FIXTURE17_GATEWAY_R0_ADDITIONS}
        self.assertEqual(material, {
            "clean_product/p1_ready_go_fixture17_authority_r0.hpp",
            "clean_product/p1_ready_go_fixture17_authority_r0_tests.cpp",
            "clean_product/p1_ready_go_native_borrow_gateway_r0_compile_only.cpp",
        })
        other = {
            ".github/workflows/flitz-clean-win32-ready-go-gateway-compile-only.yml",
            "tools/ci/flitz_clean_win32_ready_go_gateway_compile_only_r0.ps1",
        }
        paths = sorted(material | other)
        self.assertEqual(doc["transition"]["added"], paths)
        self.assertEqual(
            doc["transition"]["before_shape_sha256"],
            "f9824f84da54fc6d1110be26edfd8acbc07f978573103b7b4d08e92ca6cdff7a",
        )
        self.assertEqual(
            doc["transition"]["current_shape_sha256"],
            "e1396fd5dd4ab0b1cb0f15ef85e1e758bccdc0c8a692b1df24867744cf20708a",
        )
        self.assertEqual(R.digest(R.shape_bytes(shape(before))), doc["transition"]["before_shape_sha256"])
        self.assertEqual(R.digest(R.shape_bytes(shape(base))), doc["transition"]["current_shape_sha256"])
        changed_paths = (
            ".gitattributes",
            ".github/workflows/clang-fs-l0-configuration.yml",
            ".github/workflows/clang-known-calibration.yml",
            ".github/workflows/flitz-store-preflight.yml",
            "LICENSING.md",
            "clean_product/p1_ready_go_native_borrow_no_child_controller.hpp",
            "tests/clean_generation/CMakeLists.txt",
            "tools/ci/clang_fs_l0_analyzer.py",
            "tools/ci/clang_fs_l0_configure.py",
            "tools/ci/clang_fs_l0_material.py",
            "tools/ci/clang_fs_l0_material_current.py",
            "tools/ci/clang_fs_l0_material_enrollment.json",
            "tools/ci/clang_fs_l0_profile.py",
            "tools/ci/clang_known_calibration.py",
            "tools/ci/clang_public_push_route_policy.json",
            "tools/ci/flitz_full_configured_sarif.py",
            "tools/ci/flitz_selected_sarif.py",
            "tools/ci/flitz_store_preflight_hosted.py",
            "tools/ci/test_clang_fs_l0_analyzer.py",
            "tools/ci/test_clang_fs_l0_material.py",
            "tools/ci/test_clang_fs_l0_profile.py",
            "tools/ci/test_clang_known_calibration.py",
            "tools/ci/test_clang_public_push_gate.py",
            "tools/ci/test_clang_public_push_route.py",
            "tools/ci/test_flitz_full_configured_sarif.py",
        )
        self.assertEqual(len(changed_paths), 25)
        current = content_change(*changed_paths)
        result = self.classify(current, before, doc, static_raw=encode(static), require_automatic=True)
        self.assertEqual(
            (result["decision"], result["changed"], result["docs"], result["selected"], result["shape_changed"]),
            ("PILOT", 30, 0, 30, True),
        )
        self.assertEqual(sorted(row[0] for row in result["roster"] if row[1] == "ENROLLED_TRANSITION"), paths)
        for path in paths:
            role = "MATERIAL" if path in material else "OTHER_SELECTED"
            self.assertIn([path, "100644", role], doc["rows"])
            self.assertEqual(path in {row[0] for row in static["material"]}, path in material)
            result = self.classify(content_change(path), base, doc, static_raw=encode(static))
            self.assertEqual(result["roster"], [[path, role]])
            for bad_role in ("DOC_ONLY", "GATE_INPUT", "OTHER_SELECTED" if path in material else "MATERIAL"):
                wrong_role = copy.deepcopy(doc)
                next(row for row in wrong_role["rows"] if row[0] == path)[2] = bad_role
                self.rejected(
                    "route-policy",
                    lambda wrong_role=wrong_role: self.classify(
                        current, before, wrong_role, static_raw=encode(static), require_automatic=True
                    ),
                )
            missing = dict(current)
            del missing[path]
            self.rejected(
                "route-shape",
                lambda missing=missing: self.classify(
                    missing, before, doc, static_raw=encode(static), require_automatic=True
                ),
            )
            wrong_mode = dict(current)
            wrong_mode[path] = ("100755", current[path][1], current[path][2])
            self.rejected(
                "route-shape",
                lambda wrong_mode=wrong_mode: self.classify(
                    wrong_mode, before, doc, static_raw=encode(static), require_automatic=True
                ),
            )
        extra = dict(current)
        extra["clean_product/p1_ready_go_unapproved_gateway_r0.hpp"] = ("100644", "blob", M.native("blob", b"unapproved"))
        self.rejected(
            "route-shape", lambda: self.classify(extra, before, doc, static_raw=encode(static), require_automatic=True)
        )
        missing_policy = dict(current)
        missing_policy[self.policy_role] = before[self.policy_role]
        self.rejected(
            "route-transition",
            lambda: self.classify(missing_policy, before, doc, static_raw=encode(static), require_automatic=True),
        )
        for prior_path in prior_doc["transition"]["added"]:
            role = next(row[2] for row in prior_doc["rows"] if prior_path == row[0])
            self.assertIn([prior_path, "100644", role], doc["rows"])
        for gate_path in R.AUTOMATIC_SARIF_GATE_INPUTS:
            self.assertIn([gate_path, "100644", "GATE_INPUT"], doc["rows"])

    def test_exact_cfapi_failed_completion_v60_enrollment_transition(self):
        doc, static = self.historical_cfapi_failed_completion_v60()
        base = leaves_for(doc, static)

        def content_change(*paths):
            current = dict(base)
            for path in paths:
                changed_path(current, path)
            return current

        prior_doc, prior_static = self.historical_cfapi_link_class_v59()
        before = leaves_for(prior_doc, prior_static)
        material = {path for path, _ in M.CLEAN_CFAPI_FAILED_COMPLETION_R0_ADDITIONS}
        self.assertEqual(material, {
            "src/clean_cfapi_failed_completion_r0.hpp",
            "tests/test_clean_cfapi_failed_completion_r0.cpp",
        })
        paths = sorted(material)
        self.assertEqual(doc["transition"]["added"], paths)
        self.assertEqual(
            doc["transition"]["before_shape_sha256"],
            "2aae7ddd096e956d144c0cf3afc2271a23f2a48adc3a82a809f9f6710eefb935",
        )
        self.assertEqual(
            doc["transition"]["current_shape_sha256"],
            "f9824f84da54fc6d1110be26edfd8acbc07f978573103b7b4d08e92ca6cdff7a",
        )
        self.assertEqual(R.digest(R.shape_bytes(shape(before))), doc["transition"]["before_shape_sha256"])
        self.assertEqual(R.digest(R.shape_bytes(shape(base))), doc["transition"]["current_shape_sha256"])
        changed_paths = (
            ".gitattributes",
            ".github/workflows/clang-fs-l0-configuration.yml",
            ".github/workflows/clang-known-calibration.yml",
            ".github/workflows/flitz-cfapi-link-class-census-r0.yml",
            ".github/workflows/flitz-store-preflight.yml",
            "LICENSING.md",
            "tests/clean_generation/CMakeLists.txt",
            "tools/ci/clang_fs_l0_analyzer.py",
            "tools/ci/clang_fs_l0_configure.py",
            "tools/ci/clang_fs_l0_material.py",
            "tools/ci/clang_fs_l0_material_current.py",
            "tools/ci/clang_fs_l0_material_enrollment.json",
            "tools/ci/clang_fs_l0_profile.py",
            "tools/ci/clang_known_calibration.py",
            "tools/ci/clang_public_push_route_policy.json",
            "tools/ci/flitz_clean_cfapi_full_link_class_census_r0.ps1",
            "tools/ci/flitz_full_configured_sarif.py",
            "tools/ci/flitz_selected_sarif.py",
            "tools/ci/flitz_store_preflight_hosted.py",
            "tools/ci/test_clang_fs_l0_analyzer.py",
            "tools/ci/test_clang_fs_l0_material.py",
            "tools/ci/test_clang_fs_l0_profile.py",
            "tools/ci/test_clang_known_calibration.py",
            "tools/ci/test_clang_public_push_gate.py",
            "tools/ci/test_clang_public_push_route.py",
            "tools/ci/test_flitz_full_configured_sarif.py",
        )
        self.assertEqual(len(changed_paths), 26)
        current = content_change(*changed_paths)
        result = self.classify(current, before, doc, static_raw=encode(static), require_automatic=True)
        self.assertEqual(
            (result["decision"], result["changed"], result["docs"], result["selected"], result["shape_changed"]),
            ("PILOT", 28, 0, 28, True),
        )
        self.assertEqual(sorted(row[0] for row in result["roster"] if row[1] == "ENROLLED_TRANSITION"), paths)
        for path in paths:
            self.assertIn([path, "100644", "MATERIAL"], doc["rows"])
            result = self.classify(content_change(path), base, doc, static_raw=encode(static))
            self.assertEqual(result["roster"], [[path, "MATERIAL"]])
            for bad_role in ("DOC_ONLY", "GATE_INPUT", "OTHER_SELECTED"):
                wrong_role = copy.deepcopy(doc)
                next(row for row in wrong_role["rows"] if row[0] == path)[2] = bad_role
                self.rejected(
                    "route-policy",
                    lambda wrong_role=wrong_role: self.classify(
                        current, before, wrong_role, static_raw=encode(static), require_automatic=True
                    ),
                )
            missing = dict(current)
            del missing[path]
            self.rejected(
                "route-shape",
                lambda missing=missing: self.classify(
                    missing, before, doc, static_raw=encode(static), require_automatic=True
                ),
            )
            wrong_mode = dict(current)
            wrong_mode[path] = ("100755", current[path][1], current[path][2])
            self.rejected(
                "route-shape",
                lambda wrong_mode=wrong_mode: self.classify(
                    wrong_mode, before, doc, static_raw=encode(static), require_automatic=True
                ),
            )
        extra = dict(current)
        extra["src/clean_cfapi_unapproved_failed_completion.hpp"] = ("100644", "blob", M.native("blob", b"unapproved"))
        self.rejected(
            "route-shape", lambda: self.classify(extra, before, doc, static_raw=encode(static), require_automatic=True)
        )
        missing_policy = dict(current)
        missing_policy[self.policy_role] = before[self.policy_role]
        self.rejected(
            "route-transition",
            lambda: self.classify(missing_policy, before, doc, static_raw=encode(static), require_automatic=True),
        )
        for prior_path in prior_doc["transition"]["added"]:
            role = next(row[2] for row in prior_doc["rows"] if prior_path == row[0])
            self.assertIn([prior_path, "100644", role], doc["rows"])
        for gate_path in R.AUTOMATIC_SARIF_GATE_INPUTS:
            self.assertIn([gate_path, "100644", "GATE_INPUT"], doc["rows"])

    def test_exact_cfapi_link_class_v59_enrollment_transition(self):
        doc, static = self.historical_cfapi_link_class_v59()
        base = leaves_for(doc, static)

        def content_change(*paths):
            current = dict(base)
            for path in paths:
                changed_path(current, path)
            return current
        prior_doc, prior_static = self.historical_cfapi_neutral_and_token_trace_v58()
        before = leaves_for(prior_doc, prior_static)
        paths = [
            ".github/workflows/flitz-cfapi-link-class-census-r0.yml",
            "tools/ci/flitz_clean_cfapi_full_link_class_census_r0.ps1",
            "tools/ci/flitz_clean_cfapi_full_link_class_census_r0_contract.ps1",
            "tools/ci/testdata/flitz_clean_cfapi_full_link_class_census_r0_fixtures.json",
            "tools/ci/testdata/flitz_clean_cfapi_full_link_class_census_r0_name_class_fixtures.json",
        ]
        self.assertEqual(doc["transition"]["added"], paths)
        self.assertEqual(doc["transition"]["before_shape_sha256"],
                         "ba4e9d1a15cf27ce1020d450dfc40dcfc460e0d7cf3959b1b59bb0b382b85582")
        self.assertEqual(doc["transition"]["current_shape_sha256"],
                         "2aae7ddd096e956d144c0cf3afc2271a23f2a48adc3a82a809f9f6710eefb935")
        self.assertEqual(R.digest(R.shape_bytes(shape(before))), doc["transition"]["before_shape_sha256"])
        self.assertEqual(R.digest(R.shape_bytes(shape(base))), doc["transition"]["current_shape_sha256"])
        self.assertEqual(static, prior_static)
        changed_paths = (
            ".gitattributes",
            ".github/workflows/clang-fs-l0-configuration.yml",
            ".github/workflows/clang-known-calibration.yml",
            ".github/workflows/flitz-store-preflight.yml",
            "LICENSING.md",
            "tools/ci/clang_fs_l0_analyzer.py",
            "tools/ci/clang_fs_l0_configure.py",
            "tools/ci/clang_known_calibration.py",
            "tools/ci/clang_public_push_route_policy.json",
            "tools/ci/flitz_full_configured_sarif.py",
            "tools/ci/flitz_store_preflight_hosted.py",
            "tools/ci/test_clang_fs_l0_analyzer.py",
            "tools/ci/test_clang_fs_l0_profile.py",
            "tools/ci/test_clang_known_calibration.py",
            "tools/ci/test_clang_public_push_gate.py",
            "tools/ci/test_clang_public_push_route.py",
        )
        self.assertEqual(len(changed_paths), 16)
        current = dict(base)
        for path in changed_paths:
            changed_path(current, path)
        result = self.classify(current, before, doc, static_raw=encode(static), require_automatic=True)
        self.assertEqual(
            (result["decision"], result["changed"], result["docs"], result["selected"], result["shape_changed"]),
            ("PILOT", 21, 0, 21, True),
        )
        self.assertEqual(sorted(row[0] for row in result["roster"] if row[1]=="ENROLLED_TRANSITION"), paths)
        for path in paths:
            self.assertIn([path, "100644", "OTHER_SELECTED"], doc["rows"])
            self.assertNotIn(path, {row[0] for row in static["material"]})
            result = self.classify(content_change(path), base, doc, static_raw=encode(static))
            self.assertEqual(result["roster"], [[path, "OTHER_SELECTED"]])
            self.assertEqual(result["decision"], "PILOT")
            for bad_role in ("DOC_ONLY", "MATERIAL", "GATE_INPUT"):
                wrong_role = copy.deepcopy(doc)
                next(row for row in wrong_role["rows"] if row[0]==path)[2] = bad_role
                self.rejected("route-policy", lambda wrong_role=wrong_role: self.classify(
                    current, before, wrong_role, static_raw=encode(static), require_automatic=True))
            missing = dict(current)
            del missing[path]
            self.rejected("route-shape", lambda: self.classify(
                missing, before, doc, static_raw=encode(static), require_automatic=True))
            wrong_mode = dict(current)
            wrong_mode[path] = ("100755", current[path][1], current[path][2])
            self.rejected("route-shape", lambda: self.classify(
                wrong_mode, before, doc, static_raw=encode(static), require_automatic=True))
        for prior_path in prior_doc["transition"]["added"]:
            role = next(row[2] for row in prior_doc["rows"] if prior_path==row[0])
            self.assertIn([prior_path, "100644", role], doc["rows"])
        extra = dict(current)
        extra["tools/ci/flitz_unapproved_link_class.py"] = ("100644", "blob", M.native("blob", b"unapproved"))
        self.rejected("route-shape", lambda: self.classify(
            extra, before, doc, static_raw=encode(static), require_automatic=True))
        missing_policy = dict(current)
        missing_policy[self.policy_role] = before[self.policy_role]
        self.rejected("route-transition", lambda: self.classify(
            missing_policy, before, doc, static_raw=encode(static), require_automatic=True))
        for gate_path in R.AUTOMATIC_SARIF_GATE_INPUTS:
            self.assertIn([gate_path, "100644", "GATE_INPUT"], doc["rows"])

    def test_exact_cfapi_neutral_and_token_trace_v58_enrollment_transition(self):
        doc, static = self.historical_cfapi_neutral_and_token_trace_v58()
        base = leaves_for(doc, static)

        def content_change(*paths):
            current = dict(base)
            for path in paths:
                changed_path(current, path)
            return current
        prior_doc, prior_static = self.historical_tracked_cfapi_same_held_v57()
        before = leaves_for(prior_doc, prior_static)
        paths = [
            ".github/workflows/flitz-cfapi-link-input-neutral-r0.yml",
            "tools/ci/flitz_clean_cfapi_full_link_input_metadata_r0.ps1",
            "tools/ci/flitz_clean_cfapi_full_link_input_metadata_r0_contract.ps1",
            "tools/ci/testdata/flitz_clean_cfapi_full_link_input_metadata_r0_graph.json",
            "tools/ci/testdata/flitz_clean_cfapi_full_link_input_metadata_r0_wire.json",
        ]
        self.assertEqual(doc["transition"]["added"], paths)
        self.assertEqual(doc["transition"]["before_shape_sha256"],
                         "ef20e5980b0a3d23775f45d3ec51eb7468740c5f74e6ffd24fe60cccdf5c13df")
        self.assertEqual(doc["transition"]["current_shape_sha256"],
                         "ba4e9d1a15cf27ce1020d450dfc40dcfc460e0d7cf3959b1b59bb0b382b85582")
        self.assertEqual(R.digest(R.shape_bytes(shape(before))), doc["transition"]["before_shape_sha256"])
        self.assertEqual(R.digest(R.shape_bytes(shape(base))), doc["transition"]["current_shape_sha256"])
        self.assertEqual(static, prior_static)
        changed_paths = (
            ".gitattributes",
            ".github/workflows/clang-fs-l0-configuration.yml",
            ".github/workflows/clang-known-calibration.yml",
            ".github/workflows/flitz-store-preflight.yml",
            ".github/workflows/p0-cfapi-caller-token-metadata.yml",
            "LICENSING.md",
            "tools/ci/clang_fs_l0_analyzer.py",
            "tools/ci/clang_fs_l0_configure.py",
            "tools/ci/clang_known_calibration.py",
            "tools/ci/clang_public_push_route_policy.json",
            "tools/ci/flitz_cfapi_caller_token_bootstrap.ps1",
            "tools/ci/flitz_cfapi_caller_token_vault.ps1",
            "tools/ci/flitz_full_configured_sarif.py",
            "tools/ci/flitz_store_preflight_hosted.py",
            "tools/ci/test_clang_fs_l0_analyzer.py",
            "tools/ci/test_clang_fs_l0_profile.py",
            "tools/ci/test_clang_known_calibration.py",
            "tools/ci/test_clang_public_push_gate.py",
            "tools/ci/test_clang_public_push_route.py",
        )
        self.assertEqual(len(changed_paths), 19)
        current = dict(base)
        for path in changed_paths:
            changed_path(current, path)
        result = self.classify(current, before, doc, static_raw=encode(static), require_automatic=True)
        self.assertEqual(
            (result["decision"], result["changed"], result["docs"], result["selected"], result["shape_changed"]),
            ("PILOT", 24, 0, 24, True),
        )
        self.assertEqual(sorted(row[0] for row in result["roster"] if row[1]=="ENROLLED_TRANSITION"), paths)
        for path in paths:
            self.assertIn([path, "100644", "OTHER_SELECTED"], doc["rows"])
            self.assertNotIn(path, {row[0] for row in static["material"]})
            result = self.classify(content_change(path), base, doc, static_raw=encode(static))
            self.assertEqual(result["roster"], [[path, "OTHER_SELECTED"]])
            self.assertEqual(result["decision"], "PILOT")
            for bad_role in ("DOC_ONLY", "MATERIAL", "GATE_INPUT"):
                wrong_role = copy.deepcopy(doc)
                next(row for row in wrong_role["rows"] if row[0]==path)[2] = bad_role
                self.rejected(
                    "route-policy",
                    lambda wrong_role=wrong_role: self.classify(
                        current, before, wrong_role, static_raw=encode(static), require_automatic=True),
                )
            missing = dict(current)
            del missing[path]
            self.rejected(
                "route-shape", lambda: self.classify(missing, before, doc, static_raw=encode(static), require_automatic=True),
            )
            wrong_mode = dict(current)
            wrong_mode[path] = ("100755", current[path][1], current[path][2])
            self.rejected(
                "route-shape", lambda: self.classify(wrong_mode, before, doc, static_raw=encode(static), require_automatic=True),
            )
        for path in (
            ".github/workflows/p0-cfapi-caller-token-metadata.yml",
            "tools/ci/flitz_cfapi_caller_token_bootstrap.ps1",
            "tools/ci/flitz_cfapi_caller_token_vault.ps1",
        ):
            self.assertIn([path, "100644", "OTHER_SELECTED"], doc["rows"])
            self.assertNotIn(path, paths)
            result = self.classify(content_change(path), base, doc, static_raw=encode(static))
            self.assertEqual(result["roster"], [[path, "OTHER_SELECTED"]])
            self.assertEqual(result["decision"], "PILOT")
        extra = dict(current)
        extra["tools/ci/flitz_unapproved_neutral.py"] = ("100644", "blob", M.native("blob", b"unapproved"))
        self.rejected(
            "route-shape", lambda: self.classify(extra, before, doc, static_raw=encode(static), require_automatic=True),
        )
        missing_policy = dict(current)
        missing_policy[self.policy_role] = before[self.policy_role]
        self.rejected(
            "route-transition",
            lambda: self.classify(missing_policy, before, doc, static_raw=encode(static), require_automatic=True),
        )
        for prior_path in prior_doc["transition"]["added"]:
            role = next(row[2] for row in prior_doc["rows"] if prior_path==row[0])
            self.assertIn([prior_path, "100644", role], doc["rows"])
        for gate_path in R.AUTOMATIC_SARIF_GATE_INPUTS:
            self.assertIn([gate_path, "100644", "GATE_INPUT"], doc["rows"])

    def test_exact_tracked_cfapi_same_held_actor_v57_enrollment_transition(self):
        doc, static = self.historical_tracked_cfapi_same_held_v57()
        base = leaves_for(doc, static)

        def content_change(*paths):
            current = dict(base)
            for path in paths:
                changed_path(current, path)
            return current

        prior_doc, prior_static = self.historical_product_operation_policy_v56()
        before = leaves_for(prior_doc, prior_static)
        path = "tools/ci/flitz_clean_cfapi_same_held_archive_relation_r0.ps1"
        self.assertEqual(doc["transition"]["added"], [path])
        self.assertEqual(
            doc["transition"]["before_shape_sha256"],
            "08a50595e16f4723f4f4d0f5c0ed5b7ec6cd5d4745e462802045ed0de336115a",
        )
        self.assertEqual(
            doc["transition"]["current_shape_sha256"],
            "ef20e5980b0a3d23775f45d3ec51eb7468740c5f74e6ffd24fe60cccdf5c13df",
        )
        self.assertEqual(R.digest(R.shape_bytes(shape(before))), doc["transition"]["before_shape_sha256"])
        self.assertEqual(R.digest(R.shape_bytes(shape(base))), doc["transition"]["current_shape_sha256"])
        self.assertEqual(static, prior_static)
        changed_paths = (
            ".gitattributes",
            ".github/workflows/clang-fs-l0-configuration.yml",
            ".github/workflows/clang-known-calibration.yml",
            ".github/workflows/flitz-clean-cfapi-generation-r0-compile-only.yml",
            ".github/workflows/flitz-store-preflight.yml",
            "LICENSING.md",
            "tools/ci/clang_fs_l0_analyzer.py",
            "tools/ci/clang_fs_l0_configure.py",
            "tools/ci/clang_known_calibration.py",
            "tools/ci/clang_public_push_route_policy.json",
            "tools/ci/flitz_full_configured_sarif.py",
            "tools/ci/flitz_store_preflight_hosted.py",
            "tools/ci/test_clang_fs_l0_analyzer.py",
            "tools/ci/test_clang_fs_l0_profile.py",
            "tools/ci/test_clang_known_calibration.py",
            "tools/ci/test_clang_public_push_gate.py",
            "tools/ci/test_clang_public_push_route.py",
        )
        self.assertEqual(len(changed_paths), 17)
        current = content_change(*changed_paths)
        result = self.classify(current, before, doc, static_raw=encode(static), require_automatic=True)
        self.assertEqual(
            (result["decision"], result["changed"], result["docs"], result["selected"], result["shape_changed"]),
            ("PILOT", 18, 0, 18, True),
        )
        self.assertEqual(sorted(row[0] for row in result["roster"] if row[1] == "ENROLLED_TRANSITION"), [path])
        self.assertIn([path, "100644", "OTHER_SELECTED"], doc["rows"])
        self.assertNotIn(path, {row[0] for row in static["material"]})
        result = self.classify(content_change(path), base, doc, static_raw=encode(static))
        self.assertEqual(result["roster"], [[path, "OTHER_SELECTED"]])
        self.assertEqual(result["decision"], "PILOT")
        for bad_role in ("DOC_ONLY", "MATERIAL", "GATE_INPUT"):
            wrong_role = copy.deepcopy(doc)
            next(row for row in wrong_role["rows"] if row[0] == path)[2] = bad_role
            self.rejected(
                "route-policy",
                lambda wrong_role=wrong_role: self.classify(
                    current, before, wrong_role, static_raw=encode(static), require_automatic=True
                ),
            )
        missing = dict(current)
        del missing[path]
        self.rejected(
            "route-shape", lambda: self.classify(missing, before, doc, static_raw=encode(static), require_automatic=True)
        )
        wrong_mode = dict(current)
        wrong_mode[path] = ("100755", current[path][1], current[path][2])
        self.rejected(
            "route-shape",
            lambda: self.classify(wrong_mode, before, doc, static_raw=encode(static), require_automatic=True),
        )
        extra = dict(current)
        extra["tools/ci/flitz_unapproved_same_held.ps1"] = ("100644", "blob", M.native("blob", b"unapproved"))
        self.rejected(
            "route-shape", lambda: self.classify(extra, before, doc, static_raw=encode(static), require_automatic=True)
        )
        missing_policy = dict(current)
        missing_policy[self.policy_role] = before[self.policy_role]
        self.rejected(
            "route-transition",
            lambda: self.classify(missing_policy, before, doc, static_raw=encode(static), require_automatic=True),
        )
        for prior_path in prior_doc["transition"]["added"]:
            role = next(row[2] for row in prior_doc["rows"] if row[0] == prior_path)
            self.assertIn([prior_path, "100644", role], doc["rows"])
        for gate_path in R.AUTOMATIC_SARIF_GATE_INPUTS:
            self.assertIn([gate_path, "100644", "GATE_INPUT"], doc["rows"])

    def test_exact_store_product_operation_policy_r0_v56_enrollment_transition(self):
        doc, static = self.historical_product_operation_policy_v56()
        base = leaves_for(doc, static)

        def content_change(*paths):
            current = dict(base)
            for path in paths:
                changed_path(current, path)
            return current

        prior_doc, prior_static = self.historical_combined_record_lane_and_store_entitlement_v55()
        before = leaves_for(prior_doc, prior_static)
        material = {path for path, _ in M.CLEAN_STORE_PRODUCT_OPERATION_POLICY_R0_ADDITIONS}
        self.assertEqual(material, {
            "include/flitz/commerce/store_product_operation_policy_r0.hpp",
            "tests/store_product_operation_policy_r0_tests.cpp",
        })
        paths = sorted(material)
        self.assertEqual(doc["transition"]["added"], paths)
        self.assertEqual(
            doc["transition"]["before_shape_sha256"],
            "bca26cd191de9d10e883a627f87520d802283adb56dea80719005cd794c6109e",
        )
        self.assertEqual(
            doc["transition"]["current_shape_sha256"],
            "08a50595e16f4723f4f4d0f5c0ed5b7ec6cd5d4745e462802045ed0de336115a",
        )
        self.assertEqual(R.digest(R.shape_bytes(shape(before))), doc["transition"]["before_shape_sha256"])
        self.assertEqual(R.digest(R.shape_bytes(shape(base))), doc["transition"]["current_shape_sha256"])
        changed_paths = (
            ".gitattributes",
            ".github/workflows/clang-fs-l0-configuration.yml",
            ".github/workflows/clang-known-calibration.yml",
            ".github/workflows/flitz-store-preflight.yml",
            "LICENSING.md",
            "tests/commerce/CMakeLists.txt",
            "tests/commerce/README.md",
            "tools/ci/clang_fs_l0_analyzer.py",
            "tools/ci/clang_fs_l0_configure.py",
            "tools/ci/clang_fs_l0_material.py",
            "tools/ci/clang_fs_l0_material_current.py",
            "tools/ci/clang_fs_l0_material_enrollment.json",
            "tools/ci/clang_fs_l0_profile.py",
            "tools/ci/clang_known_calibration.py",
            "tools/ci/clang_public_push_route_policy.json",
            "tools/ci/flitz_full_configured_sarif.py",
            "tools/ci/flitz_selected_sarif.py",
            "tools/ci/flitz_store_preflight_hosted.py",
            "tools/ci/test_clang_fs_l0_analyzer.py",
            "tools/ci/test_clang_fs_l0_material.py",
            "tools/ci/test_clang_fs_l0_profile.py",
            "tools/ci/test_clang_known_calibration.py",
            "tools/ci/test_clang_public_push_gate.py",
            "tools/ci/test_clang_public_push_route.py",
            "tools/ci/test_flitz_full_configured_sarif.py",
        )
        self.assertEqual(len(changed_paths), 25)
        current = content_change(*changed_paths)
        result = self.classify(current, before, doc, static_raw=encode(static), require_automatic=True)
        self.assertEqual(
            (result["decision"], result["changed"], result["docs"], result["selected"], result["shape_changed"]),
            ("PILOT", 27, 0, 27, True),
        )
        self.assertEqual(sorted(row[0] for row in result["roster"] if row[1] == "ENROLLED_TRANSITION"), paths)
        for path in paths:
            self.assertIn([path, "100644", "MATERIAL"], doc["rows"])
            result = self.classify(content_change(path), base, doc, static_raw=encode(static))
            self.assertEqual(result["roster"], [[path, "MATERIAL"]])
            for bad_role in ("DOC_ONLY", "GATE_INPUT", "OTHER_SELECTED"):
                wrong_role = copy.deepcopy(doc)
                next(row for row in wrong_role["rows"] if row[0] == path)[2] = bad_role
                self.rejected(
                    "route-policy",
                    lambda wrong_role=wrong_role: self.classify(
                        current, before, wrong_role, static_raw=encode(static), require_automatic=True
                    ),
                )
            missing = dict(current)
            del missing[path]
            self.rejected(
                "route-shape",
                lambda missing=missing: self.classify(
                    missing, before, doc, static_raw=encode(static), require_automatic=True
                ),
            )
            wrong_mode = dict(current)
            wrong_mode[path] = ("100755", current[path][1], current[path][2])
            self.rejected(
                "route-shape",
                lambda wrong_mode=wrong_mode: self.classify(
                    wrong_mode, before, doc, static_raw=encode(static), require_automatic=True
                ),
            )
        extra = dict(current)
        extra["include/flitz/commerce/unapproved_v56.hpp"] = ("100644", "blob", M.native("blob", b"unapproved"))
        self.rejected(
            "route-shape", lambda: self.classify(extra, before, doc, static_raw=encode(static), require_automatic=True)
        )
        missing_policy = dict(current)
        missing_policy[self.policy_role] = before[self.policy_role]
        self.rejected(
            "route-transition",
            lambda: self.classify(missing_policy, before, doc, static_raw=encode(static), require_automatic=True),
        )
        for prior_path in prior_doc["transition"]["added"]:
            role = next(row[2] for row in prior_doc["rows"] if prior_path == row[0])
            self.assertIn([prior_path, "100644", role], doc["rows"])
        for gate_path in R.AUTOMATIC_SARIF_GATE_INPUTS:
            self.assertIn([gate_path, "100644", "GATE_INPUT"], doc["rows"])

    def test_exact_combined_record_lane_and_store_entitlement_v55_enrollment_transition(self):
        doc, static = self.historical_combined_record_lane_and_store_entitlement_v55()
        base = leaves_for(doc, static)

        def content_change(*paths):
            current = dict(base)
            for path in paths:
                changed_path(current, path)
            return current

        prior_doc, prior_static = self.historical_cfapi_local_projection_v54()
        before = leaves_for(prior_doc, prior_static)
        record = {path for path, _ in M.CLEAN_COMMON_CPU_PAID_RECORD_LANE_V1_ADDITIONS}
        entitlement = {path for path, _ in M.CLEAN_STORE_ENTITLEMENT_ADAPTER_R0_ADDITIONS}
        self.assertEqual(record, {
            "research/common_cpu_block/owned_paid_record_lane_v1.cpp",
            "research/common_cpu_block/owned_paid_record_lane_v1.hpp",
            "research/common_cpu_block/test_owned_paid_record_lane_v1.cpp",
        })
        self.assertEqual(entitlement, {
            "include/flitz/commerce/store_entitlement_adapter_r0.hpp",
            "tests/store_entitlement_adapter_r0_tests.cpp",
        })
        self.assertTrue(record.isdisjoint(entitlement))
        material = record | entitlement
        other = {"tools/ci/flitz_clean_shipping_closure.py",
                 "tools/ci/test_flitz_clean_shipping_closure.py"}
        paths = sorted(material | other)
        self.assertEqual(doc["transition"]["added"],paths)
        self.assertEqual(doc["transition"]["before_shape_sha256"],"3af04f04060d0e48d98d0ac944a9723a6eced6c2c5076cb37912e87be6405abe")
        self.assertEqual(doc["transition"]["current_shape_sha256"],"bca26cd191de9d10e883a627f87520d802283adb56dea80719005cd794c6109e")
        self.assertEqual(R.digest(R.shape_bytes(shape(before))),doc["transition"]["before_shape_sha256"])
        self.assertEqual(R.digest(R.shape_bytes(shape(base))),doc["transition"]["current_shape_sha256"])
        changed_paths = (
            ".gitattributes",
            ".github/workflows/clang-fs-l0-configuration.yml",
            ".github/workflows/clang-known-calibration.yml",
            ".github/workflows/flitz-store-preflight.yml",
            "LICENSING.md",
            "research/common_cpu_block/CMakeLists.txt",
            "research/common_cpu_block/README.md",
            "tests/commerce/CMakeLists.txt",
            "tests/commerce/README.md",
            "tools/ci/clang_fs_l0_analyzer.py",
            "tools/ci/clang_fs_l0_configure.py",
            "tools/ci/clang_fs_l0_material.py",
            "tools/ci/clang_fs_l0_material_current.py",
            "tools/ci/clang_fs_l0_material_enrollment.json",
            "tools/ci/clang_fs_l0_profile.py",
            "tools/ci/clang_known_calibration.py",
            "tools/ci/clang_public_push_route_policy.json",
            "tools/ci/flitz_full_configured_sarif.py",
            "tools/ci/flitz_selected_sarif.py",
            "tools/ci/flitz_store_preflight_hosted.py",
            "tools/ci/test_clang_fs_l0_analyzer.py",
            "tools/ci/test_clang_fs_l0_material.py",
            "tools/ci/test_clang_fs_l0_profile.py",
            "tools/ci/test_clang_known_calibration.py",
            "tools/ci/test_clang_public_push_gate.py",
            "tools/ci/test_clang_public_push_route.py",
            "tools/ci/test_flitz_full_configured_sarif.py",
            "tools/ci/test_flitz_store_preflight_hosted.py",
        )
        current = content_change(*changed_paths)
        result = self.classify(current,before,doc,static_raw=encode(static),require_automatic=True)
        self.assertEqual((result["decision"],result["changed"],result["docs"],result["selected"],result["shape_changed"]),
                         ("PILOT",35,0,35,True))
        self.assertEqual(sorted(row[0] for row in result["roster"] if row[1]=="ENROLLED_TRANSITION"),paths)
        for path in paths:
            role = "MATERIAL" if path in material else "OTHER_SELECTED"
            self.assertIn([path,"100644",role],doc["rows"])
            result = self.classify(content_change(path),base,doc,static_raw=encode(static))
            self.assertEqual(result["roster"],[[path,role]])
            for bad_role in ("DOC_ONLY","MATERIAL","GATE_INPUT","OTHER_SELECTED"):
                if bad_role==role:
                    continue
                wrong_role=copy.deepcopy(doc)
                next(row for row in wrong_role["rows"] if row[0]==path)[2]=bad_role
                self.rejected("route-policy",lambda wrong_role=wrong_role:self.classify(current,before,wrong_role,static_raw=encode(static),require_automatic=True))
            missing=dict(current);del missing[path]
            self.rejected("route-shape",lambda missing=missing:self.classify(missing,before,doc,static_raw=encode(static),require_automatic=True))
            wrong_mode=dict(current);wrong_mode[path]=("100755",current[path][1],current[path][2])
            self.rejected("route-shape",lambda wrong_mode=wrong_mode:self.classify(wrong_mode,before,doc,static_raw=encode(static),require_automatic=True))
        extra=dict(current);extra["research/common_cpu_block/unapproved_v55.cpp"]=("100644","blob",M.native("blob",b"unapproved"))
        self.rejected("route-shape",lambda:self.classify(extra,before,doc,static_raw=encode(static),require_automatic=True))
        missing_policy=dict(current);missing_policy[self.policy_role]=before[self.policy_role]
        self.rejected("route-transition",lambda:self.classify(missing_policy,before,doc,static_raw=encode(static),require_automatic=True))
        for prior_path in prior_doc["transition"]["added"]:
            role=next(row[2] for row in prior_doc["rows"] if prior_path==row[0])
            self.assertIn([prior_path,"100644",role],doc["rows"])
        for gate_path in R.AUTOMATIC_SARIF_GATE_INPUTS:
            self.assertIn([gate_path,"100644","GATE_INPUT"],doc["rows"])

    def test_exact_clean_product_p1_cfapi_local_projection_r0_enrollment_transition(self):
        doc, static = self.historical_cfapi_local_projection_v54()
        base = leaves_for(doc, static)
        def content_change(*paths):
            current = dict(base)
            for path in paths:
                changed_path(current, path)
            return current
        prior_doc, prior_static = self.historical_code_alert_counts_v53()
        before = leaves_for(prior_doc, prior_static)
        material = {path for path, _ in M.CLEAN_PRODUCT_P1_CFAPI_LOCAL_PROJECTION_R0_ADDITIONS}
        self.assertEqual(material, {
            "clean_product/p1_cfapi_local_projection_r0_callback.hpp",
            "clean_product/p1_cfapi_local_projection_r0_compile_only.cpp",
            "clean_product/p1_cfapi_local_projection_r0_fixture.hpp",
            "clean_product/p1_cfapi_local_projection_r0_owners.hpp",
        })
        workflow = ".github/workflows/flitz-clean-cfapi-generation-r0-compile-only.yml"
        paths = sorted(material | {workflow})
        self.assertEqual(doc["transition"]["added"],paths)
        self.assertEqual(doc["transition"]["before_shape_sha256"],"3b4d7fd4af31abad96f547c796f84f7309cc442ed10c9e0903e507e55cdc4115")
        self.assertEqual(doc["transition"]["current_shape_sha256"],"3af04f04060d0e48d98d0ac944a9723a6eced6c2c5076cb37912e87be6405abe")
        self.assertEqual(R.digest(R.shape_bytes(shape(before))),doc["transition"]["before_shape_sha256"])
        self.assertEqual(R.digest(R.shape_bytes(shape(base))),doc["transition"]["current_shape_sha256"])
        changed_paths = (
            ".gitattributes",
            ".github/workflows/clang-fs-l0-configuration.yml",
            ".github/workflows/clang-known-calibration.yml",
            "LICENSING.md",
            "tools/ci/clang_fs_l0_analyzer.py",
            "tools/ci/clang_fs_l0_configure.py",
            "tools/ci/clang_fs_l0_material.py",
            "tools/ci/clang_fs_l0_material_current.py",
            "tools/ci/clang_fs_l0_material_enrollment.json",
            "tools/ci/clang_fs_l0_profile.py",
            "tools/ci/clang_known_calibration.py",
            "tools/ci/clang_public_push_route_policy.json",
            "tools/ci/flitz_full_configured_sarif.py",
            "tools/ci/flitz_selected_sarif.py",
            "tools/ci/test_clang_fs_l0_analyzer.py",
            "tools/ci/test_clang_fs_l0_material.py",
            "tools/ci/test_clang_fs_l0_profile.py",
            "tools/ci/test_clang_known_calibration.py",
            "tools/ci/test_clang_public_push_gate.py",
            "tools/ci/test_clang_public_push_route.py",
            "tools/ci/test_flitz_full_configured_sarif.py",
        )
        current = content_change(*changed_paths)
        result = self.classify(current,before,doc,static_raw=encode(static),require_automatic=True)
        self.assertEqual((result["decision"],result["changed"],result["docs"],result["selected"],result["shape_changed"]),
                         ("PILOT",26,0,26,True))
        self.assertEqual(sorted(row[0] for row in result["roster"] if row[1]=="ENROLLED_TRANSITION"),paths)
        for path in paths:
            role = "MATERIAL" if path in material else "OTHER_SELECTED"
            self.assertIn([path,"100644",role],doc["rows"])
            result = self.classify(content_change(path),base,doc,static_raw=encode(static))
            self.assertEqual(result["roster"],[[path,role]])
            for bad_role in ("DOC_ONLY","MATERIAL","GATE_INPUT","OTHER_SELECTED"):
                if bad_role==role:
                    continue
                wrong_role=copy.deepcopy(doc)
                next(row for row in wrong_role["rows"] if row[0]==path)[2]=bad_role
                self.rejected("route-policy",lambda:self.classify(current,before,wrong_role,static_raw=encode(static),require_automatic=True))
            missing=dict(current);del missing[path]
            self.rejected("route-shape",lambda:self.classify(missing,before,doc,static_raw=encode(static),require_automatic=True))
            wrong_mode=dict(current);wrong_mode[path]=("100755",current[path][1],current[path][2])
            self.rejected("route-shape",lambda:self.classify(wrong_mode,before,doc,static_raw=encode(static),require_automatic=True))
        extra=dict(current);extra["clean_product/unapproved_cfapi_local_projection.cpp"]=("100644","blob",M.native("blob",b"unapproved"))
        self.rejected("route-shape",lambda:self.classify(extra,before,doc,static_raw=encode(static),require_automatic=True))
        missing_policy=dict(current);missing_policy[self.policy_role]=before[self.policy_role]
        self.rejected("route-transition",lambda:self.classify(missing_policy,before,doc,static_raw=encode(static),require_automatic=True))
        for prior_path in prior_doc["transition"]["added"]:
            role=next(row[2] for row in prior_doc["rows"] if prior_path==row[0])
            self.assertIn([prior_path,"100644",role],doc["rows"])
        for gate_path in R.AUTOMATIC_SARIF_GATE_INPUTS:
            self.assertIn([gate_path,"100644","GATE_INPUT"],doc["rows"])


    def test_exact_code_alert_counts_strict_dormant_enrollment_transition(self):
        doc, static = self.historical_code_alert_counts_v53()
        base = leaves_for(doc, static)
        def content_change(*paths):
            current = dict(base)
            for path in paths:
                changed_path(current, path)
            return current
        prior_doc, prior_static = self.historical_fake_publication_v52()
        before = leaves_for(prior_doc, prior_static)
        paths = [
            ".github/workflows/flitz-code-alert-counts.yml",
            "tools/ci/flitz_code_alert_counts.py",
            "tools/ci/test_flitz_code_alert_counts.py",
        ]
        self.assertEqual(doc["transition"]["added"],paths)
        self.assertEqual(doc["transition"]["before_shape_sha256"],"771c20242784af6396b820b2712083a91c255ca06be57417f345c66e44a39610")
        self.assertEqual(doc["transition"]["current_shape_sha256"],"3b4d7fd4af31abad96f547c796f84f7309cc442ed10c9e0903e507e55cdc4115")
        self.assertEqual(R.digest(R.shape_bytes(shape(before))),doc["transition"]["before_shape_sha256"])
        self.assertEqual(R.digest(R.shape_bytes(shape(base))),doc["transition"]["current_shape_sha256"])
        changed_paths = (
            "tools/ci/clang_public_push_route_policy.json",
            "tools/ci/test_clang_public_push_route.py",
            "LICENSING.md",
            ".gitattributes",
            "tools/ci/clang_known_calibration.py",
            "tools/ci/clang_fs_l0_configure.py",
            "tools/ci/flitz_full_configured_sarif.py",
            "tools/ci/clang_fs_l0_analyzer.py",
            "tools/ci/test_clang_fs_l0_analyzer.py",
            "tools/ci/test_clang_known_calibration.py",
            "tools/ci/test_clang_fs_l0_profile.py",
            ".github/workflows/clang-fs-l0-configuration.yml",
            "tools/ci/test_clang_public_push_gate.py",
            ".github/workflows/clang-known-calibration.yml",
        )
        current = content_change(*changed_paths)
        result = self.classify(current,before,doc,static_raw=encode(static),require_automatic=True)
        self.assertEqual((result["decision"],result["changed"],result["docs"],result["selected"],result["shape_changed"]),
                         ("PILOT",17,0,17,True))
        self.assertEqual(sorted(row[0] for row in result["roster"] if row[1]=="ENROLLED_TRANSITION"),paths)
        for path in paths:
            self.assertIn([path,"100644","OTHER_SELECTED"],doc["rows"])
            result = self.classify(content_change(path),base,doc,static_raw=encode(static))
            self.assertEqual(result["roster"],[[path,"OTHER_SELECTED"]])
            self.assertEqual(result["decision"],"PILOT")
            for bad_role in ("DOC_ONLY","MATERIAL","GATE_INPUT"):
                wrong_role=copy.deepcopy(doc)
                next(row for row in wrong_role["rows"] if row[0]==path)[2]=bad_role
                self.rejected("route-policy",lambda:self.classify(current,before,wrong_role,static_raw=encode(static),require_automatic=True))
            missing=dict(current);del missing[path]
            self.rejected("route-shape",lambda:self.classify(missing,before,doc,static_raw=encode(static),require_automatic=True))
            wrong_mode=dict(current);wrong_mode[path]=("100755",current[path][1],current[path][2])
            self.rejected("route-shape",lambda:self.classify(wrong_mode,before,doc,static_raw=encode(static),require_automatic=True))
        extra=dict(current);extra["tools/ci/flitz_code_alert_counts_unreviewed.py"]=("100644","blob",M.native("blob",b"unapproved"))
        self.rejected("route-shape",lambda:self.classify(extra,before,doc,static_raw=encode(static),require_automatic=True))
        missing_policy=dict(current);missing_policy[self.policy_role]=before[self.policy_role]
        self.rejected("route-transition",lambda:self.classify(missing_policy,before,doc,static_raw=encode(static),require_automatic=True))
        for prior_path in prior_doc["transition"]["added"]:
            role=next(row[2] for row in prior_doc["rows"] if prior_path==row[0])
            self.assertIn([prior_path,"100644",role],doc["rows"])
        for gate_path in R.AUTOMATIC_SARIF_GATE_INPUTS:
            self.assertIn([gate_path,"100644","GATE_INPUT"],doc["rows"])



    def test_exact_clean_product_p1_fake_publication_models_enrollment_transition(self):
        doc, static = self.historical_fake_publication_v52()
        base = leaves_for(doc, static)
        def content_change(*paths):
            current = dict(base)
            for path in paths:
                changed_path(current, path)
            return current
        prior_doc, prior_static = self.historical_common_ruff_v51()
        before = leaves_for(prior_doc, prior_static)
        material = {path for path, _ in M.CLEAN_PRODUCT_P1_FAKE_PUBLICATION_MODELS_ADDITIONS}
        paths = sorted(material)
        self.assertEqual(paths, [
            "clean_product/p1_clean_file_ui_fake_native_confirmation.hpp",
            "clean_product/p1_clean_file_ui_fake_native_confirmation_tests.cpp",
            "clean_product/restore_publication_r0.hpp",
            "clean_product/restore_publication_r0_tests.cpp",
        ])
        self.assertEqual(doc["transition"]["added"],paths)
        self.assertEqual(doc["transition"]["before_shape_sha256"],"8a6c27bbcb34273673b021af09bce193796e2a663f15969ec27720209b99bbc5")
        self.assertEqual(doc["transition"]["current_shape_sha256"],"771c20242784af6396b820b2712083a91c255ca06be57417f345c66e44a39610")
        self.assertEqual(R.digest(R.shape_bytes(shape(before))),doc["transition"]["before_shape_sha256"])
        self.assertEqual(R.digest(R.shape_bytes(shape(base))),doc["transition"]["current_shape_sha256"])
        changed_paths = (self.policy_role, "LICENSING.md", ".gitattributes",
                         "tools/ci/clang_fs_l0_material_enrollment.json",
                         ".github/workflows/clang-fs-l0-configuration.yml",
                         "tools/ci/clang_fs_l0_material.py",
                         "tools/ci/clang_fs_l0_material_current.py",
                         "tools/ci/test_clang_fs_l0_material.py",
                         "tools/ci/test_clang_public_push_route.py",
                         ".github/workflows/flitz-security-coverage-receipt.yml",
                         "clean_product/CMakeLists.txt",
                         "docs/STORE_ZERO_FEE_DRIVER_EVIDENCE.md")
        current = content_change(*changed_paths)
        result = self.classify(current,before,doc,static_raw=encode(static),require_automatic=True)
        self.assertEqual((result["decision"],result["changed"],result["docs"],result["selected"],result["shape_changed"]),
                         ("PILOT",16,1,15,True))
        self.assertEqual(sorted(row[0] for row in result["roster"] if row[1]=="ENROLLED_TRANSITION"),paths)
        for path, role in (
                ("clean_product/CMakeLists.txt", "MATERIAL"),
                (".github/workflows/flitz-security-coverage-receipt.yml", "OTHER_SELECTED"),
                ("docs/STORE_ZERO_FEE_DRIVER_EVIDENCE.md", "DOC_ONLY")):
            self.assertIn([path,"100644",role],doc["rows"])
            self.assertIn([path,role],result["roster"])
        for path in paths:
            self.assertIn([path,"100644","MATERIAL"],doc["rows"])
            self.assertEqual(self.classify(content_change(path),base,doc,static_raw=encode(static))["roster"],[[path,"MATERIAL"]])
            for bad_role in ("DOC_ONLY","OTHER_SELECTED","GATE_INPUT"):
                wrong_role=copy.deepcopy(doc)
                next(row for row in wrong_role["rows"] if row[0]==path)[2]=bad_role
                self.rejected("route-policy",lambda:self.classify(current,before,wrong_role,static_raw=encode(static),require_automatic=True))
            missing=dict(current);del missing[path]
            self.rejected("route-shape",lambda:self.classify(missing,before,doc,static_raw=encode(static),require_automatic=True))
            wrong_mode=dict(current);wrong_mode[path]=("100755",current[path][1],current[path][2])
            self.rejected("route-shape",lambda:self.classify(wrong_mode,before,doc,static_raw=encode(static),require_automatic=True))
        extra=dict(current);extra["clean_product/unapproved_fake_publication.cpp"]=("100644","blob",M.native("blob",b"unapproved"))
        self.rejected("route-shape",lambda:self.classify(extra,before,doc,static_raw=encode(static),require_automatic=True))
        missing_policy=dict(current);missing_policy[self.policy_role]=before[self.policy_role]
        self.rejected("route-transition",lambda:self.classify(missing_policy,before,doc,static_raw=encode(static),require_automatic=True))
        for prior_path in prior_doc["transition"]["added"]:
            role=next(row[2] for row in prior_doc["rows"] if prior_path==row[0])
            self.assertIn([prior_path,"100644",role],doc["rows"])
        for gate_path in R.AUTOMATIC_SARIF_GATE_INPUTS:
            self.assertIn([gate_path,"100644","GATE_INPUT"],doc["rows"])

    def test_exact_historical_reference_held_source_and_license_prefix(self):
        evidence = historical_reference(HISTORICAL, self.doc)
        historical_join(evidence, HISTORICAL_BODIES, HISTORICAL_LICENSE)
        self.assertEqual(len(evidence["roles"]), 25)
        self.assertEqual(len(evidence["relations"]), 15)
        roles = {name: role for name, _, role in self.doc["rows"]}
        for row in evidence["roles"]:
            path = row["path"]
            self.assertEqual(roles[path], "OTHER_SELECTED")
            self.assertEqual(self.classify(self.content_change(path))["roster"], [[path, "OTHER_SELECTED"]])

    def test_historical_reference_directed_refusals(self):
        evidence = historical_reference(HISTORICAL, self.doc)
        cases = []
        bad = copy.deepcopy(evidence);bad["authority"]["automaticRearm"] = True;cases.append(bad)
        bad = copy.deepcopy(evidence);bad["roles"][0]["mode"] = "100755";cases.append(bad)
        bad = copy.deepcopy(evidence);bad["roles"][1] = bad["roles"][0];cases.append(bad)
        bad = copy.deepcopy(evidence);bad["relations"][0]["event"] = "workflow_dispatch";cases.append(bad)
        bad = copy.deepcopy(evidence);bad["relations"][0]["soleChangedPath"] = "LICENSING.md";cases.append(bad)
        for bad in cases:
            with self.assertRaises(ValueError):
                historical_reference(encode(bad), self.doc)
        bad = copy.deepcopy(self.doc)
        path=evidence["roles"][0]["path"]
        next(row for row in bad["rows"] if row[0]==path)[2]="DOC_ONLY"
        with self.assertRaises(ValueError):
            historical_reference(HISTORICAL,bad)
        bad_sources=dict(HISTORICAL_BODIES);bad_sources[path]+=b"x"
        with self.assertRaises(ValueError):
            historical_join(evidence,bad_sources,HISTORICAL_LICENSE)
        bad_sources=dict(HISTORICAL_BODIES);del bad_sources[path]
        with self.assertRaises(ValueError):
            historical_join(evidence,bad_sources,HISTORICAL_LICENSE)
        with self.assertRaises(ValueError):
            historical_join(evidence,HISTORICAL_BODIES,b"x"+HISTORICAL_LICENSE[1:])
        pos=464
        before_link=b"[GNU Affero General Public License text](LICENSE)"
        after_link=b"[GNU Affero General Public License text](LICENSES/AGPL-3.0.txt)"
        source=HISTORICAL_LICENSE
        if source[pos:pos+len(after_link)]==after_link:
            legacy=source[:pos]+before_link+source[pos+len(after_link):]
            corrected=source
        else:
            self.assertEqual(source[pos:pos+len(before_link)],before_link)
            legacy=source
            corrected=source[:pos]+after_link+source[pos+len(before_link):]
        historical_join(evidence,HISTORICAL_BODIES,legacy)
        historical_join(evidence,HISTORICAL_BODIES,corrected)
        for bad in (
            corrected[:pos]+after_link.replace(b"3.0",b"3.1")+corrected[pos+len(after_link):],
            corrected[:pos]+after_link+after_link+corrected[pos+len(after_link):],
            corrected[:pos]+b"x"+corrected[pos:],
            corrected[:pos-1]+b"x"+corrected[pos:],
        ):
            with self.assertRaises(ValueError):
                historical_join(evidence,HISTORICAL_BODIES,bad)

    def test_existing_readme_only_noop(self):
        result = self.classify(self.content_change("README.md"))
        self.assertEqual((result["decision"],result["docs"],result["selected"]),("NOT_SELECTED",1,0))
        marker = R.marker({"result":result},G)
        self.assertIn("state=NOT_SELECTED",marker)
        self.assertIn("publisher=NO compiler=NO scanner=NO upload=NO",marker)
        self.assertIn("repository_coverage=UNASSESSED",marker)
        self.assertNotIn("CLEAN",marker)

    def test_multiple_known_docs_noop(self):
        result = self.classify(self.content_change("README.md", "docs/brand/flitzfs-cover-dark.svg"))
        self.assertEqual((result["decision"],result["changed"],result["docs"]),("NOT_SELECTED",2,2))

    def test_material_change_selected(self):
        result = self.classify(self.content_change(self.material))
        self.assertEqual(result["decision"],"PILOT")
        self.assertEqual(result["roster"],[[self.material,"MATERIAL"]])

    def test_cmake_change_selected(self):
        result = self.classify(self.content_change("CMakeLists.txt"))
        self.assertEqual(result["roster"],[["CMakeLists.txt","MATERIAL"]])
        self.assertEqual(result["decision"],"PILOT")

    def test_gate_change_selected(self):
        result = self.classify(self.content_change(self.gate_role))
        self.assertEqual(result["roster"],[[self.gate_role,"GATE_INPUT"]])

    def test_other_path_conservative_selected(self):
        result = self.classify(self.content_change(self.other))
        self.assertEqual(result["roster"],[[self.other,"OTHER_SELECTED"]])
        self.assertEqual(result["decision"],"PILOT")

    def test_codecov_other_selected_shape_repair_remains_fail_closed(self):
        # A config-only push precedes the reviewed route-policy repair.
        # Reproduce the exact route category without replacing any frozen fixture.
        path = ".github/codecov.yml"
        prior_doc = copy.deepcopy(self.coverage_doc)
        previous = leaves_for(prior_doc, self.static)
        self.assertNotIn(path, previous)
        unregistered = dict(previous)
        unregistered[path] = ("100644", "blob", M.native("blob", b"invented coverage policy"))
        self.rejected("route-shape", lambda: self.classify(
            unregistered, previous, prior_doc, require_automatic=True))

        repaired = copy.deepcopy(prior_doc)
        repaired["rows"] = sorted(repaired["rows"] + [[path, "100644", "OTHER_SELECTED"]])
        repaired["transition"] = {
            "before_shape_sha256": R.digest(R.shape_bytes(shape(previous))),
            "current_shape_sha256": R.digest(R.shape_bytes(shape(unregistered))),
            "added": [path], "removed": [], "mode_changes": [],
        }
        current = dict(unregistered)
        changed_path(current, self.policy_role)
        result = self.classify(current, unregistered, repaired, require_automatic=True)
        self.assertEqual((result["decision"], result["roster"], result["shape_changed"]),
                         ("PILOT", [[self.policy_role, "GATE_INPUT"]], False))
        later = dict(current)
        changed_path(later, path)
        result = self.classify(later, current, repaired, require_automatic=True)
        self.assertEqual((result["decision"], result["roster"], result["shape_changed"]),
                         ("PILOT", [[path, "OTHER_SELECTED"]], False))
        self.rejected("route-shape", lambda: self.classify(
            current, unregistered, prior_doc, require_automatic=True))
        tampered = copy.deepcopy(repaired)
        next(row for row in tampered["rows"] if row[0] == path)[2] = "DOC_ONLY"
        self.rejected("route-policy", lambda: self.classify(
            current, unregistered, tampered, require_automatic=True))
        tampered = copy.deepcopy(repaired)
        tampered["transition"]["current_shape_sha256"] = "0" * 64
        self.rejected("route-transition", lambda: self.classify(
            current, unregistered, tampered, require_automatic=True))

    def test_mixed_docs_and_selected(self):
        result = self.classify(self.content_change("README.md", self.material))
        self.assertEqual((result["decision"],result["docs"],result["selected"]),("PILOT",1,1))

    def test_unknown_new_and_missing_path_hold(self):
        current = dict(self.base)
        current["docs/new-unenrolled.md"] = ("100644","blob",M.native("blob",b"new"))
        self.rejected("route-shape",lambda:self.classify(current))
        current = dict(self.base)
        del current["README.md"]
        self.rejected("route-shape",lambda:self.classify(current))

    def test_explicit_new_doc_transition_is_never_noop(self):
        current = dict(self.base)
        path = "docs/new-enrolled.md"
        current[path] = ("100644","blob",M.native("blob",b"new"))
        doc = self.transition_doc(current,self.base)
        for entry in doc["rows"]:
            if entry[0] == path:
                entry[2] = "DOC_ONLY"
        result = self.classify(current,doc=doc)
        self.assertEqual(result["decision"],"PILOT")
        self.assertIn([path,"ENROLLED_TRANSITION"],result["roster"])

    def test_explicit_removed_doc_transition_is_selected(self):
        current = dict(self.base)
        del current["README.md"]
        doc = self.transition_doc(current,self.base)
        result = self.classify(current,doc=doc)
        self.assertEqual(result["decision"],"PILOT")
        self.assertIn(["README.md","ENROLLED_REMOVAL"],result["roster"])

    def test_explicit_mode_transition_is_selected(self):
        current = dict(self.base)
        current["README.md"] = ("100755","blob",current["README.md"][2])
        doc = self.transition_doc(current,self.base)
        for entry in doc["rows"]:
            if entry[0] == "README.md":
                entry[2] = "OTHER_SELECTED"
        result = self.classify(current,doc=doc)
        self.assertEqual(result["decision"],"PILOT")
        self.assertIn(["README.md","ENROLLED_TRANSITION"],result["roster"])

    def test_transition_requires_policy_change_and_exact_shape(self):
        current = dict(self.base)
        current["docs/new-enrolled.md"] = ("100644","blob",M.native("blob",b"new"))
        doc = self.transition_doc(current,self.base)
        current[self.policy_role] = self.base[self.policy_role]
        self.rejected("route-transition",lambda:self.classify(current,doc=doc))
        changed_path(current,self.policy_role)
        doc["transition"]["before_shape_sha256"] = "0"*64
        self.rejected("route-transition",lambda:self.classify(current,doc=doc))

    def test_route_policy_not_source_enrollment(self):
        current = dict(self.base)
        current["src/new_unenrolled.cpp"] = ("100644","blob",M.native("blob",b"new"))
        doc = self.transition_doc(current,self.base)
        self.rejected("route-material",lambda:self.classify(current,doc=doc))

    def test_fixed_vendor_and_excluded_native_locks(self):
        self.rejected("route-material",lambda:self.classify(self.content_change(self.fixed)))
        self.rejected("route-material",lambda:self.classify(self.content_change(self.excluded)))

    def test_nonregular_native_mode_hold(self):
        current = dict(self.base)
        current["README.md"] = ("120000","blob",current["README.md"][2])
        self.rejected("route-nonregular",lambda:self.classify(current))

    def test_complete_native_tree_identity(self):
        current = self.content_change("README.md")
        raw, _ = synthetic_tree(current)
        bad = b"\0".join(record for record in raw[:-1].split(b"\0")
                         if not record.startswith(b"040000 tree ")) + b"\0"
        self.rejected("route-native",lambda:self.classify(current,current_tree=bad))
        prior, _ = synthetic_tree(self.base)
        self.rejected("route-native",lambda:self.classify(current,before_tree=prior+b"x"))

    def test_native_commit_and_parent_identity(self):
        current = self.content_change("README.md")
        self.rejected("commit-identity",lambda:self.classify(current,bad_head=True))
        self.rejected("commit-parent",lambda:self.classify(current,wrong_parent=True))

    def test_complete_changed_roster_identity(self):
        current = self.content_change("README.md", self.material)
        self.rejected("changed-exact",lambda:self.classify(current,changed=b"README.md\0"))
        self.rejected("changed-format",lambda:self.classify(current,changed=b"README.md\0README.md\0"))
        self.rejected("changed-roster",lambda:self.classify(current,changed=b"../outside\0"))

    def test_docs_role_never_relabels_source_or_gate(self):
        for p in (self.material,self.gate_role,"CMakeLists.txt"):
            doc = copy.deepcopy(self.doc)
            for entry in doc["rows"]:
                if entry[0] == p:
                    entry[2] = "DOC_ONLY"
            self.rejected("route-policy",lambda:R.decode_policy(encode(doc),STATIC,M,G))

    def test_marker_rejects_malformed_or_clean(self):
        val = self.classify(self.content_change("README.md"))
        for bad in ({"decision":"CLEAN"},{"selected":1},{"docs":True},{"shape_changed":1},
                    {"roster":[["README.md","MATERIAL"]]},{"repository_coverage":"COMPLETE"}):
            self.rejected("route-output",lambda:R.marker({"result":{**val,**bad}},G))

    def test_changed_shape_never_hides_current_policy_pin(self):
        doc = copy.deepcopy(self.doc)
        doc["transition"]["current_shape_sha256"] = "0"*64
        self.rejected("route-transition",lambda:self.classify(self.content_change("README.md"),doc=doc))


    def synthetic_pilot_receipt(self, result):
        head_raw = (result["head"] + "\n").encode("ascii")
        commands = [{"stdout_bytes": len(head_raw), "stdout_sha256": R.digest(head_raw),
                     "stderr_bytes": 0, "rc": 0, "retired": True}]
        for index in range(1, 6):
            digest = {4: result["current_tree_roster_sha256"],
                      5: result["before_tree_roster_sha256"]}.get(index, "f"*64)
            commands.append({"stdout_bytes": 100 + index, "stdout_sha256": digest,
                             "stderr_bytes": 0, "rc": 0, "retired": True})
        return {"schema": "flitz-fs-clang-public-push/2",
                "claim": {"head": result["head"], "before": result["before"], "commits": 1},
                "result": result, "event_sha256": "a"*64, "git_sha256": "b"*64,
                "commands": commands, "scope": "NATIVE_ROUTE_ONLY_BEFORE_SUPPLIER",
                "repository_coverage": "UNASSESSED"}

    def test_pilot_basis_exact_complete_stable_receipt(self):
        actual = self.classify(self.content_change(self.material))
        receipt = self.synthetic_pilot_receipt(actual)
        self.assertEqual(R.pilot_basis(receipt, G), receipt)
        self.assertEqual(R.pilot_basis(json.loads(json.dumps(receipt)), G), receipt)
        other = self.synthetic_pilot_receipt(self.classify(self.content_change(self.other)))
        self.assertNotEqual(R.pilot_basis(other, G), R.pilot_basis(receipt, G))

    def test_pilot_basis_refuses_legacy_noop_and_incomplete_claim(self):
        actual = self.classify(self.content_change(self.material))
        receipt = self.synthetic_pilot_receipt(actual)
        for bad in (None, {**receipt, "schema": "flitz-fs-clang-public-push/1"},
                    {**receipt, "scope": "PILOT_ONLY_BEFORE_SUPPLIER"},
                    {**receipt, "claim": {**receipt["claim"], "commits": True}},
                    {**receipt, "claim": {**receipt["claim"], "head": "0"*40}},
                    self.synthetic_pilot_receipt(self.classify(self.content_change("README.md")))):
            self.rejected("route-output", lambda: R.pilot_basis(bad, G))

    def test_pilot_basis_refuses_command_or_result_drift(self):
        actual = self.classify(self.content_change(self.material))
        receipt = self.synthetic_pilot_receipt(actual)
        for index, key, value in ((0, "stdout_sha256", "0"*64),
                                  (4, "stdout_sha256", "0"*64),
                                  (5, "stdout_sha256", "0"*64),
                                  (2, "retired", False), (2, "rc", True),
                                  (2, "stderr_bytes", 1), (2, "stdout_bytes", 0)):
            bad = copy.deepcopy(receipt)
            bad["commands"][index][key] = value
            self.rejected("route-output", lambda: R.pilot_basis(bad, G))
        for bad in ({**receipt, "commands": receipt["commands"][:-1]},
                    {**receipt, "result": {**actual, "shape_changed": True}},
                    {**receipt, "result": {**actual, "current_tree_roster_sha256": "x"}},
                    {**receipt, "result": {**actual, "unknown": None}}):
            self.rejected("route-output", lambda: R.pilot_basis(bad, G))
