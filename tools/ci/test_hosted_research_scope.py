#!/usr/bin/env python3
"""Regression: an HTTP-200 retired AMD page must not qualify as current research."""
import asyncio
from contextlib import redirect_stdout
import hashlib
import io
import json
from pathlib import Path
import sys
import tempfile
from types import SimpleNamespace
import unittest
from unittest.mock import patch
import hosted_research as subject
from hosted_research import qualify_source_scope, ROCM_WARP_SOURCES, COMPRESSION_LEARNED_SOURCES, COMPRESSION_SYSTEMS_SOURCES, ROCM_AMORTIZATION_SOURCES
from hosted_research import RELEASE_SOURCE_GROUPS, WINDOWS_HELPER_DEPENDENCY_SOURCES

class SourceScopeTests(unittest.TestCase):
    def setUp(self):
        self.row=dict(success=True,native_success=True,http_status=200,final_http_status=200,
            expected_content=True,failure_category="",error="",capture="original.native.json",
            capture_sha256="a"*64)

    def test_actual_retired_banner_preserves_native_evidence(self):
        text=("This ROCm on Radeon™ and Ryzen™ documentation covers releases through 7.2.1. "
              "Starting with ROCm Core SDK 7.13.0, documentation is unified across all supported hardware.")
        result=qualify_source_scope("rocm-windows-hardware",self.row,text)
        self.assertFalse(result["success"])
        self.assertFalse(result["expected_content"])
        self.assertEqual(result["failure_category"],"retired_documentation_scope")
        self.assertIn("7.2.1",result["error"])
        for key in ("native_success","http_status","final_http_status","capture","capture_sha256"):
            self.assertEqual(result[key],self.row[key])
        self.assertTrue(self.row["success"])

    def test_case_and_layout_do_not_hide_the_banner(self):
        for group in ("amd","rocm-current","rocm-windows-hardware","rocm-warp"):
            with self.subTest(group=group):
                result=qualify_source_scope(group,self.row,
                    "DOCUMENTATION\n COVERS\t RELEASES through 7.2.1.")
                self.assertFalse(result["success"])

    def test_current_and_windows_sources_preserve_the_original_receipt(self):
        self.assertIs(qualify_source_scope("rocm-current",self.row,
            "ROCm Core SDK 10.1.0 release notes, 2026-10-05"),self.row)
        self.assertIs(qualify_source_scope("windows-adapter-identity",self.row,
            "documentation covers releases through 7.2.1"),self.row)

    def test_existing_native_failure_keeps_its_original_reason(self):
        row=dict(self.row,success=False,native_success=False,error="robots denied",
            failure_category="robots_denied")
        self.assertIs(qualify_source_scope("rocm-current",row,
            "documentation covers releases through 7.2.1"),row)
        self.assertEqual(row["error"],"robots denied")

class WarpSourceAdmission(unittest.TestCase):
    def test_three_closed_versioned_amd_pages(self):
        self.assertEqual(len(ROCM_WARP_SOURCES),3)
        names=set();urls=set()
        for name,url,marker,term in ROCM_WARP_SOURCES:
            self.assertNotIn(name,names);self.assertNotIn(url,urls)
            names.add(name);urls.add(url)
            self.assertTrue(url.startswith("https://rocm.docs.amd.com/projects/HIP/en/docs-10.1.0/"))
            self.assertNotIn("/latest/",url);self.assertNotIn("/develop/",url)
            self.assertTrue(marker);self.assertTrue(term)
    def test_warp_scope_preserves_original_native_failure(self):
        row=dict(success=False,native_success=False,http_status=403,error="robots denied",
                 failure_category="robots_denied",capture="denied.native.json",capture_sha256="b"*64)
        self.assertIs(qualify_source_scope("rocm-warp",row,
            "documentation covers releases through 7.2.1"),row)

class WarpContentScope(unittest.TestCase):
    def setUp(self):
        self.row=dict(success=True,native_success=True,http_status=200,final_http_status=200,
            expected_content=True,error="",failure_category="",url=ROCM_WARP_SOURCES[0][1],
            capture="retained.native.json",capture_sha256="c"*64)
        # Short markers observed in the retained native 10.1.0 language capture.
        self.content="HIP 7.16.0 Documentation\n# HIP C++ language extensions\n__syncthreads\nwarp"
    def test_observed_language_page_does_not_require_absent_syncwarp(self):
        self.assertNotIn("__syncwarp",self.content)
        self.assertIs(qualify_source_scope("rocm-warp",self.row,self.content),self.row)
    def test_wrong_version_and_uri_preserve_native_capture_identity(self):
        for row,text in ((self.row,self.content.replace("7.16.0","7.15.0")),
                         (dict(self.row,url="https://example.invalid/page"),self.content)):
            with self.subTest(row=row,text=text):
                result=qualify_source_scope("rocm-warp",row,text)
                self.assertFalse(result["success"])
                self.assertEqual(result["failure_category"],"unexpected_documentation_scope")
                for key in ("native_success","http_status","final_http_status","capture","capture_sha256"):
                    self.assertEqual(result[key],row[key])
                self.assertTrue(row["success"])
    def test_title_only_page_does_not_qualify(self):
        result=qualify_source_scope("rocm-warp",self.row,self.content.replace("__syncthreads",""))
        self.assertFalse(result["success"])
        self.assertEqual(result["failure_category"],"unexpected_documentation_scope")


class CompressionSourceScope(unittest.TestCase):
    def test_closed_recent_primary_urls_and_unique_names(self):
        rows=COMPRESSION_LEARNED_SOURCES+COMPRESSION_SYSTEMS_SOURCES
        self.assertEqual(len(rows),6)
        self.assertEqual(len({row[0] for row in rows}),6)
        self.assertEqual(len({row[1] for row in rows}),6)
        for _,url,marker,term in rows:
            self.assertTrue(url.startswith(("https://arxiv.org/html/26",
                "https://dl.acm.org/doi/10.1145/3802078",
                "https://www.mdpi.com/2079-9292/15/20/4712")))
            self.assertTrue(marker and term)
    def test_all_six_full_scope_admissions_and_rejections(self):
        for group,rows in (("compression-learned",COMPRESSION_LEARNED_SOURCES),
                           ("compression-systems",COMPRESSION_SYSTEMS_SOURCES)):
            for _,url,marker,term in rows:
                row=dict(success=True,url=url,native_success=True,http_status=200,
                    capture="retained.native.json",capture_sha256="d"*64)
                content=marker+"\n"+term+"\n"+("primary body "*200)
                with self.subTest(url=url):
                    self.assertIs(qualify_source_scope(group,row,content),row)
                    for changed,text in ((row,marker+" "+term),
                                         (row,content.replace(marker,"wrong title")),
                                         (dict(row,url="https://example.invalid/page"),content)):
                        result=qualify_source_scope(group,changed,text)
                        self.assertFalse(result["success"])
                        self.assertEqual(result["failure_category"],"unexpected_compression_source_scope")
                        self.assertEqual(result["capture_sha256"],row["capture_sha256"])
                        self.assertTrue(changed["success"])
    def test_native_denials_remain_failures(self):
        row=dict(success=False,url=COMPRESSION_LEARNED_SOURCES[0][1],
            native_success=False,error="robots denied",failure_category="robots_denied")
        self.assertIs(qualify_source_scope("compression-learned",row,"x"*3000),row)

class AmortizationSourceScope(unittest.TestCase):
    def test_closed_current_sdk_urls(self):
        self.assertEqual(len(ROCM_AMORTIZATION_SOURCES),4)
        self.assertEqual(len({row[0] for row in ROCM_AMORTIZATION_SOURCES}),4)
        self.assertEqual(len({row[1] for row in ROCM_AMORTIZATION_SOURCES}),4)
        for _,url,marker,term in ROCM_AMORTIZATION_SOURCES:
            self.assertTrue(url.startswith("https://rocm.docs.amd.com/projects/HIP/en/docs-10.1.0/"))
            self.assertTrue(marker.startswith("# "))
            self.assertTrue(term)

    def test_wrong_version_uri_partial_body_and_native_denial(self):
        for _,url,marker,term in ROCM_AMORTIZATION_SOURCES:
            row=dict(success=True,url=url,native_success=True,http_status=200,
                capture="kept.native.json",capture_sha256="e"*64)
            text="HIP 7.16.0 Documentation\n"+marker+"\n"+term+"\n"+("source body "*220)
            with self.subTest(url=url):
                self.assertIs(qualify_source_scope("rocm-amortization",row,text),row)
                for changed,body in ((row,text.replace("7.16.0","7.15.0")),
                        (row,text.replace(marker,"wrong heading")),
                        (row,marker+" "+term),
                        (dict(row,url=url.replace("docs-10.1.0","latest")),text)):
                    result=qualify_source_scope("rocm-amortization",changed,body)
                    self.assertFalse(result["success"])
                    self.assertEqual(result["failure_category"],"unexpected_amortization_source_scope")
                    self.assertEqual(result["capture_sha256"],row["capture_sha256"])
                    self.assertTrue(changed["success"])
                denied=dict(row,success=False,error="robots denied",failure_category="robots_denied")
                self.assertIs(qualify_source_scope("rocm-amortization",denied,text),denied)

class HelperDependencyScope(unittest.TestCase):
    def test_closed_handle_and_storage_contracts(self):
        self.assertEqual(len(WINDOWS_HELPER_DEPENDENCY_SOURCES),4)
        self.assertEqual(len({row[1] for row in WINDOWS_HELPER_DEPENDENCY_SOURCES}),4)
        for _,url,marker,term in WINDOWS_HELPER_DEPENDENCY_SOURCES:
            self.assertTrue(url.startswith("https://learn.microsoft.com/en-us/windows/win32/api/"))
            row=dict(success=True,url=url,native_success=True,http_status=200,
                capture="retained.native.json",capture_sha256="f"*64)
            body=marker+"\n"+term+"\n"+("substantive API contract "*110)
            self.assertIs(qualify_source_scope("windows-helper-dependencies",row,body),row)
            for changed,text in ((dict(row,url="https://example.invalid/"),body),
                    (row,marker+" "+term),(row,body.replace(term,"unrelated text"))):
                result=qualify_source_scope("windows-helper-dependencies",changed,text)
                self.assertFalse(result["success"])
                self.assertFalse(result["expected_content"])
                self.assertEqual(result["failure_category"],"unexpected_helper_dependency_scope")
                self.assertEqual(result["capture_sha256"],row["capture_sha256"])
                self.assertTrue(changed["success"])

    def test_native_denial_keeps_original_failure(self):
        row=dict(success=False,url=WINDOWS_HELPER_DEPENDENCY_SOURCES[0][1],
            native_success=False,error="robots denied",failure_category="robots_denied")
        self.assertIs(qualify_source_scope("windows-helper-dependencies",row,"x"*3000),row)

class ReleaseSourceScope(unittest.TestCase):
    def test_selected_publishers_require_both_substantive_markers(self):
        for group, sources in RELEASE_SOURCE_GROUPS.items():
            self.assertEqual(len({name for name, *_ in sources}),len(sources))
            self.assertEqual(len({url for _,url,_,_ in sources}),len(sources))
            for name,url,marker,term in sources:
                with self.subTest(group=group,name=name):
                    row=dict(success=True,url=url,native_success=True,http_status=200,
                        capture="retained.native.json",capture_sha256="9"*64)
                    body=marker+"\n"+term+"\n"+("publisher source body "*100)
                    self.assertIs(qualify_source_scope(group,row,body),row)
                    for location,content in (("https://example.invalid/",body),
                            (url,marker+" "+term),(url,body.replace(term,"unrelated text"))):
                        result=qualify_source_scope(group,dict(row,url=location),content)
                        self.assertFalse(result["success"])
                        self.assertEqual(result["failure_category"],"unexpected_release_source_scope")
                        self.assertEqual(result["capture_sha256"],row["capture_sha256"])
                    denied=dict(row,success=False,failure_category="robots_denied")
                    self.assertIs(qualify_source_scope(group,denied,body),denied)


class NativeCaptureIntegrity(unittest.TestCase):
    url=RELEASE_SOURCE_GROUPS["windows-release-shell"][0][1]
    body="TaskbarCreated notification\n"+"Publisher body text. "*150

    def fixture(self):
        data=self.body.encode()
        row=dict(url=self.url,success=True,markdown_bytes=len(data),markdown_sha256=hashlib.sha256(data).hexdigest())
        return dict(schema=1,requested_url=self.url,provider_version=subject.PROVIDER_VERSION,
                    diagnosis=row,native_result=dict(markdown={"raw_markdown":self.body}))

    def write(self,path,native):
        data=json.dumps(native).encode()
        path.write_bytes(data)
        return dict(native["diagnosis"],capture=path.name,capture_sha256=hashlib.sha256(data).hexdigest())

    def test_exact_native_envelope_and_markdown_are_returned(self):
        with tempfile.TemporaryDirectory() as root:
            path=Path(root)/"capture.json"
            native=self.fixture()
            row=self.write(path,native)
            self.assertEqual(subject.read_native_capture(path,self.url,row),(native["native_result"],self.body))

    def test_capture_path_digest_and_growth_are_refused(self):
        with tempfile.TemporaryDirectory() as root:
            path=Path(root)/"capture.json"
            row=self.write(path,self.fixture())
            with self.assertRaisesRegex(ValueError,"filename differs"):
                subject.read_native_capture(path,self.url,dict(row,capture="other.json"))
            with path.open("ab") as stream:
                stream.write(b"\n")
            with self.assertRaisesRegex(ValueError,"size or digest differs"):
                subject.read_native_capture(path,self.url,row)
            with patch.object(subject,"MAX_CAPTURE_BYTES",64),\
                 patch.object(Path,"open",return_value=io.BytesIO(b"x"*66)) as opened:
                stream=opened.return_value
                with patch.object(stream,"read",wraps=stream.read) as read,\
                     self.assertRaisesRegex(ValueError,"size or digest differs"):
                    subject.read_native_capture(path,self.url,row)
                read.assert_called_once_with(65)

    def test_independent_result_and_provider_changes_are_refused(self):
        with tempfile.TemporaryDirectory() as root:
            path=Path(root)/"capture.json"
            for key, value in (("schema",True),("requested_url","https://example.invalid/"),
                               ("provider_version","wrong"),("native_result",dict(markdown="wrong"))):
                with self.subTest(key=key):
                    native=dict(self.fixture(),**{key:value})
                    row=self.write(path,native)
                    with self.assertRaisesRegex(ValueError,"envelope differs|markdown differs"):
                        subject.read_native_capture(path,self.url,row)
            row=self.write(path,self.fixture())
            with self.assertRaisesRegex(ValueError,"envelope differs"):
                subject.read_native_capture(path,self.url,dict(row,success=False))

    def test_native_timeout_retains_an_empty_result(self):
        with tempfile.TemporaryDirectory() as root:
            path=Path(root)/"capture.json"
            native=self.fixture()
            native.update(diagnosis=dict(url=self.url,success=False,failure_category="timeout"),native_result=None)
            row=self.write(path,native)
            self.assertEqual(subject.read_native_capture(path,self.url,row),({},""))

    def test_pipeline_retains_changed_capture_without_publishing_markdown(self):
        class Browser:
            async def __aenter__(self):
                return self

            async def __aexit__(self, *error):
                pass

        async def fetch(owner, url, marker, path):
            row=self.write(path,self.fixture())
            with path.open("ab") as stream:
                stream.write(b"\n")
            return row

        group="windows-release-shell"
        sources={group:RELEASE_SOURCE_GROUPS[group][:1]}
        modules={"tools.crawl4ai_research":SimpleNamespace(fetch=fetch),
                "crawl4ai":SimpleNamespace(AsyncWebCrawler=lambda **kwargs:Browser(),BrowserConfig=dict)}
        with tempfile.TemporaryDirectory() as root:
            args=SimpleNamespace(provider=root,output=Path(root)/"capture",source_group=group)
            with patch.dict(sys.modules,modules),patch.object(sys,"path",sys.path.copy()),\
                 patch.object(subject,"guard",return_value={}),patch.object(subject,"SOURCE_GROUPS",sources),\
                 patch.object(subject.importlib.metadata,"version",return_value=subject.PROVIDER_VERSION),\
                 redirect_stdout(io.StringIO()),self.assertRaisesRegex(RuntimeError,"No substantive source"):
                asyncio.run(subject.capture(args))
            row,=json.loads((args.output/"receipt.json").read_bytes())["sources"]
            self.assertEqual(row["failure_category"],"capture_integrity")
            self.assertTrue((args.output/row["capture"]).exists())
            self.assertFalse(any(args.output.glob("*.md")))

if __name__=="__main__":
    unittest.main()
