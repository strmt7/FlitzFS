"""Exact receipt routing, strict pointer selection and bounded navigation."""

import json
from pathlib import Path
import tempfile
import unittest
from unittest.mock import Mock

import repo_evidence as evidence


class EvidenceRouting(unittest.TestCase):
    commit = "a" * 40
    parent = "b" * 40
    path = "docs/evidence/one.json"
    other = "docs/evidence/two.json"

    def git(self, paths, parents=True):
        header = f"tree {'c'*40}\n" + (f"parent {self.parent}\n" if parents else "") + "\nmessage"
        return Mock(side_effect=[self.commit.encode()+b"\n", header.encode(), paths])

    def test_maintained_state_and_history_precede_git(self):
        git = Mock()
        state = {"key": {"evidence":self.path}, "cloud_cpu_continuation":{
            "evidence_by_commit":{self.commit:self.other}}}
        self.assertEqual(evidence.locate(state,"key",git),evidence.EvidenceLocation(self.path))
        self.assertEqual(evidence.locate(state,"aaaaaaa",git),evidence.EvidenceLocation(self.other))
        git.assert_not_called()

    def test_commit_fallback_binds_exact_blob_and_ignores_patch(self):
        git = self.git(self.path.encode()+b"\0docs/evidence/shadow.patch\0")
        location = evidence.locate({},"aaaaaaa",git)
        self.assertEqual(location,evidence.EvidenceLocation(self.path,self.commit))
        self.assertIn(self.parent,git.call_args.args)
        self.assertIn(self.commit,git.call_args.args)
        self.assertIn("--no-renames",git.call_args.args)
        reader = Mock(return_value=b'{"actual":42}')
        self.assertEqual(evidence.load_receipt(location,Path("."),reader),{"actual":42})
        reader.assert_called_once_with("show",f"{self.commit}:{self.path}")

    def test_multi_receipt_and_root_commit(self):
        paths = self.other.encode()+b"\0"+self.path.encode()+b"\0"+self.path.encode()+b"\0"
        git = self.git(paths,parents=False)
        self.assertEqual(evidence.commit_receipts("aaaaaaa",git),(self.commit,[self.path,self.other]))
        self.assertIn("--root",git.call_args.args)
        with self.assertRaisesRegex(ValueError,"--evidence-paths"):
            evidence.locate({},"aaaaaaa",self.git(paths))
        state={"cloud_cpu_continuation":{"evidence_by_commit":{self.commit:self.path}}}
        self.assertEqual(evidence.locate(state,f"aaaaaaa:{self.other}",self.git(paths)),
                         evidence.EvidenceLocation(self.other,self.commit))
        with self.assertRaisesRegex(ValueError,"not added or modified"):
            evidence.locate({}, "aaaaaaa:docs/evidence/none.json",self.git(paths))
        with self.assertRaisesRegex(ValueError,"0 JSON receipts"):
            evidence.locate({},"aaaaaaa",self.git(b""))
        with self.assertRaises(ValueError):evidence.commit_receipts("../HEAD",Mock())

    def test_shallow_boundary_is_not_root(self):
        import subprocess
        git = self.git(b"")
        git.side_effect = [self.commit.encode(), f"tree {'c'*40}\nparent {self.parent}\n\nmessage".encode(),
                           subprocess.CalledProcessError(1,["git","diff-tree"])]
        with self.assertRaises(subprocess.CalledProcessError):
            evidence.commit_receipts("aaaaaaa",git)
        self.assertIn(self.parent,git.call_args.args)
        self.assertNotIn("--root",git.call_args.args)

    def test_maintained_path_and_strict_json(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory); path = root / self.path
            path.parent.mkdir(parents=True)
            location = evidence.EvidenceLocation(self.path)
            path.write_bytes(b'{"key":true}')
            self.assertEqual(evidence.load_receipt(location,root,Mock()),{"key":True})
            for invalid in (b'{"key":1,"key":2}',b'{"key":NaN}'):
                path.write_bytes(invalid)
                with self.assertRaises(ValueError):evidence.load_receipt(location,root,Mock())
        for path in ("../a.json","docs/evidence/../x.json","docs/evidence/a\\..\\x.json","docs/evidence/C:x.json","docs/evidence/a\n.json"):
            with self.subTest(path=path),self.assertRaises(ValueError):evidence.checked_path(path)

    def test_maintained_symlink_cannot_escape_evidence(self):
        with tempfile.TemporaryDirectory() as directory:
            root=Path(directory); outside=root/"other.json"; outside.write_text("{}")
            path=root/self.path;path.parent.mkdir(parents=True)
            try:
                path.symlink_to(outside)
            except OSError:
                self.skipTest("symlink creation is not available on this host")
            with self.assertRaisesRegex(ValueError,"outside the evidence"):
                evidence.load_receipt(evidence.EvidenceLocation(self.path),root,Mock())



class EvidencePointer(unittest.TestCase):
    location=evidence.EvidenceLocation("docs/evidence/a.json","c"*40)

    def test_exact_pointer_and_escaping(self):
        value={"a/b":{"~key":[{"":12},13]},"0":"object key"}
        self.assertEqual(evidence.pointer_value(value,"/a~1b/~0key/0/"),12)
        self.assertEqual(evidence.pointer_value(value,"/0"),"object key")
        self.assertEqual(evidence.pointer_value(value,""),value)
        self.assertEqual(evidence.pointer_child("/a~1b","~key"),"/a~1b/~0key")
        for pointer in ("bad","/a~2b","/a~1b/~0key/01","/a~1b/~0key/-","/a~1b/~0key/2","/0/x","/missing"):
            with self.subTest(pointer=pointer),self.assertRaises(ValueError):evidence.pointer_value(value,pointer)

    def test_child_pagination_and_exact_value(self):
        value={"profiles":[{"summary":i,"long":"x"*500} for i in range(65)]}
        index=evidence.render_index(self.location,value,"/profiles")
        self.assertIn("array (65 items)",index)
        self.assertIn('"/profiles/31"',index)
        self.assertNotIn('"/profiles/32"',index)
        self.assertIn("Next page: --offset 32",index)
        second=evidence.render_index(self.location,value,"/profiles",32)
        self.assertIn('"/profiles/32"',second);self.assertIn("Next page: --offset 64",second)
        last=evidence.render_index(self.location,value,"/profiles",64)
        self.assertNotIn("Next page",last)
        exact=evidence.render_value(value,"/profiles/64")
        self.assertEqual(json.loads(exact),value["profiles"][64])
        child=evidence.render_index(self.location,value,"/profiles/64")
        self.assertIn("string (500 characters)",child)
        self.assertNotIn("x"*500,child)
        with self.assertRaises(ValueError):evidence.render_index(self.location,value,"/profiles",66)

    def test_index_resumes_at_first_unprinted_child(self):
        key = "a" * 400
        value = {key: [0] * 32}
        first = evidence.render_index(self.location, value, "/" + key)
        last = evidence.render_index(self.location, value, "/" + key, 28)
        self.assertTrue(first.endswith("Next page: --offset 28 (4 remaining)\n"))
        self.assertNotIn("Next page:", last)
        for page, indices in ((first, range(28)), (last, range(28, 32))):
            self.assertLessEqual(len(page.encode("utf-8")), evidence.OUTPUT_BYTES)
            self.assertEqual([row for row in page.splitlines() if "\t" in row],
                             [f'"/{key}/{i}"\t0' for i in indices])

    def test_index_charges_utf8_escaped_pointers_and_only_required_footer(self):
        # The two children fit exactly; one child with a continuation would not.
        key = "a/~a" + "\u00e9" * 6088
        value = {key: 0, "b": 0}
        page = evidence.render_index(self.location, value, "")
        self.assertEqual(len(page.encode("utf-8")), evidence.OUTPUT_BYTES)
        self.assertTrue(page.endswith('"/a~1~0a' + "\u00e9" * 6088 + '"\t0\n"/b"\t0\n'))
        with self.assertRaisesRegex(ValueError, "budget"):
            evidence.render_index(self.location, {key + "x": 0, "b": 0}, "")

    def test_index_counts_lines_including_footer(self):
        # splitlines counts each Unicode line separator, even in JSON strings.
        value = ["\u2028" * 8] * 15
        first = evidence.render_index(self.location, value, "")
        self.assertEqual(len(first.splitlines()), evidence.OUTPUT_LINES)
        self.assertTrue(first.endswith("Next page: --offset 13 (2 remaining)\n"))
        last = evidence.render_index(self.location, value, "", 13)
        self.assertIn('"/13"\t', last)
        self.assertIn('"/14"\t', last)
        self.assertNotIn("Next page:", last)

    def test_index_never_skips_an_oversized_child(self):
        value = {"a": 0, "b" * evidence.OUTPUT_BYTES: 1, "c": 2}
        first = evidence.render_index(self.location, value, "")
        self.assertTrue(first.endswith('"/a"\t0\nNext page: --offset 1 (2 remaining)\n'))
        with self.assertRaisesRegex(ValueError, "budget"):
            evidence.render_index(self.location, value, "", 1)
        self.assertNotIn("Next page:", evidence.render_index(self.location, value, "", 3))

    def test_refuse_oversized_complete_values(self):
        for value in (list(range(121)),"x"*(evidence.OUTPUT_BYTES+1)):
            with self.subTest(kind=type(value)),self.assertRaisesRegex(ValueError,"budget"):
                evidence.render_value(value,"")
        self.assertEqual(json.loads(evidence.render_value({"small":True},"")),{"small":True})


if __name__=="__main__":unittest.main()
