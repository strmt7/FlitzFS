#!/usr/bin/env python3
"""Owned archive/provisioning safety regressions, no real tools run."""
import ast
from contextlib import ExitStack
import hashlib
import io
import json
import os
from pathlib import Path, PurePosixPath
import tarfile
import tempfile
from types import SimpleNamespace
import unittest
from unittest.mock import patch
from urllib.error import HTTPError,URLError
import zipfile
import prepare_hosted_tools as tools

class Response:
    def __init__(self,data):self.data=io.BytesIO(data);self.headers={}
    def __enter__(self):return self
    def __exit__(self,*args):pass
    def read(self,n):return self.data.read(n)

class InterruptedResponse(Response):
    def read(self,n):
        block=super().read(n)
        if not block:
            raise ConnectionResetError("modeled publisher transfer reset")
        return block

class PublicProvisionReceiptTests(unittest.TestCase):
    def inputs(self,tool,system):
        version,url,size,digest=tools.ARTIFACTS[tool,system]
        private="fixture-only local identity"
        roles=("cmake","ctest") if tool=="cmake" else ("clang","clang++","ld.lld")
        download=dict(url=url,bytes=size,sha256=digest,download_attempts=1,
            tool_root="/fixture/private",binary_directory="/fixture/private/bin")
        details=dict(archive_entries=3,extracted_files=2,extracted_bytes=10,package_prefix=private,
            local_detail={"banner":private,"user":private})
        if system=="win32":
            details["windows_cmake_files"]=dict(schema="flitzfs.windows-cmake-files.v1",sha256="b"*64)
        else:
            details["archive_expanded_bytes"]=20
            if tool=="llvm":
                details.update(decoder_window_bytes=1024,decoder_window_cap_bytes=tools.MAX_TOOL_WINDOW)
        versions={name:f"{version} {private}" for name in roles}
        return tool,system,"a"*40,(3,15,3),versions,download,details

    def test_exact_public_keys_for_all_tool_platform_profiles(self):
        keys={"schema","outcome","commit","tool","platform","architecture","python","version","asset",
            "archiveBytes","archiveSha256","attempts","archiveEntries","extractedFiles","extractedBytes",
            "roles","publisherAuthentication"}
        for tool,system,extras in (("cmake","linux",{"expandedBytes"}),("cmake","win32",{"inventory"}),
                ("llvm","linux",{"expandedBytes","decoderWindowBytes","decoderCapBytes"})):
            with self.subTest(tool=tool,system=system):
                args=self.inputs(tool,system)
                public=tools.public_provision_receipt(*args)
                self.assertEqual(set(public),keys|extras)
                self.assertEqual(public["schema"],"flitzfs.hosted-tool-provision.public.v1")
                self.assertEqual(public["publisherAuthentication"],"not_proven_by_stock_receipt")
                self.assertEqual(public["archiveSha256"],args[5]["sha256"])
                self.assertEqual(public["archiveBytes"],args[5]["bytes"])
                self.assertEqual(public["python"],"3.15.3")
                self.assertEqual(public["roles"],list(args[4]))
                if system=="win32":
                    self.assertEqual(public["inventory"],dict(schema="flitzfs.windows-cmake-files.v1",
                        sha256="b"*64,independentDigestCompared=False))
                serialized=json.dumps(public)
                for excluded in ("tool_root","binary_directory","fixture-only","/fixture/private","package_prefix"):
                    self.assertNotIn(excluded,serialized)

    def test_nested_inventory_and_wrong_field_type_fail_closed(self):
        for fault in ("nested","wrong-hash","invalid-count","invalid-artifact","unknown-role","llvm-cap"):
            tool,system=("llvm","linux") if fault=="llvm-cap" else ("cmake","win32")
            args=self.inputs(tool,system)
            versions,download,details=args[4:]
            if fault=="nested":
                details["windows_cmake_files"]["filename"]={"absolute":"/fixture/private"}
            elif fault=="wrong-hash":
                details["windows_cmake_files"]["sha256"]="/fixture/private"
            elif fault=="invalid-count":
                details["extracted_files"]=True
            elif fault=="invalid-artifact":
                download["url"]="https://example.invalid/fixture"
            elif fault=="unknown-role":
                versions["fixture-private-actor"]="unpublished fixture text"
            elif fault=="llvm-cap":
                details["decoder_window_cap_bytes"]=tools.MAX_TOOL_WINDOW+1
            with self.subTest(fault=fault),self.assertRaisesRegex(RuntimeError,"^invalid public tool evidence$"):
                tools.public_provision_receipt(*args)

    def test_file_and_stdout_use_only_public_projection(self):
        source=Path(tools.__file__).read_text(encoding="utf-8")
        unit=ast.parse(source)
        main=next(node for node in unit.body if isinstance(node,ast.FunctionDef) and node.name=="main")
        emitters=[node for node in ast.walk(main) if isinstance(node,ast.Call) and
            isinstance(node.func,ast.Attribute) and ast.unparse(node.func) in ("json.dump","json.dumps")]
        self.assertEqual(sorted(ast.unparse(node.func) for node in emitters),["json.dump","json.dumps"])
        self.assertTrue(all(isinstance(node.args[0],ast.Name) and node.args[0].id=="public" for node in emitters))


class HostedMainRoutingTests(unittest.TestCase):
    def fixture(self, denied=None):
        # All strings are virtual, and no redirected control, receipt or archive
        # file is opened on the host, even if a tested operation fails.
        temp = "/fixture/runner-identity-bait"
        root = temp + "/owned-tools"
        package = root + "/unpacked/release"
        binaries = package + "/bin"
        path_sink = "/fixture/private-path-route"
        env_sink = "/fixture/private-env-route"
        expected_receipt = temp + "/flitzfs-llvm-provision.json"
        files = {}
        events = []
        printed = []
        diagnostics = []
        fake_stderr = object()

        class FakeSink:
            def __init__(self, name):
                self.name = name

            def refusal(self, phase):
                if denied == (self.name, phase):
                    raise PermissionError(13, "synthetic private denial", "/fixture/private-denial-marker")

            def __enter__(self):
                return self

            def write(self, text):
                self.refusal("write")
                files[self.name] = files.get(self.name, "") + text
                return len(text)

            def __exit__(self, kind, exc, info):
                if exc is None:
                    self.refusal("close")
                return False

        class FakePath(PurePosixPath):
            def resolve(self, strict=False):
                return self

            def is_file(self):
                return str(self) in {binaries + "/" + leaf for leaf in ("clang", "clang++", "ld.lld")}

            def open(self, mode, *, encoding):
                name = str(self)
                route = {path_sink: "path", env_sink: "env", expected_receipt: "receipt"}[name]
                self_mode = "x" if route == "receipt" else "a"
                if mode != self_mode or encoding != "utf-8":
                    raise AssertionError("Unexpected virtual open mode.")
                events.append(route)
                if denied == (route, "open"):
                    raise PermissionError(13, "synthetic private denial", "/fixture/private-denial-marker")
                return FakeSink(route)

        def print_receipt(text, *, file=None):
            if file is None:
                events.append("stdout")
                printed.append(text)
                return
            if file is not fake_stderr:
                raise AssertionError("Unexpected virtual diagnostic sink.")
            events.append("stderr")
            diagnostics.append(text)

        version, url, length, sha = tools.ARTIFACTS["llvm", "linux"]
        download = dict(url=url, bytes=length, sha256=sha, download_attempts=1)
        selected = dict(archive_entries=3, archive_expanded_bytes=12, extracted_files=3,
            extracted_bytes=12, package_prefix="private-package-name",
            decoder_window_bytes=1024, decoder_window_cap_bytes=tools.MAX_TOOL_WINDOW)
        env = dict(RUNNER_TEMP=temp, GITHUB_SHA="a" * 40,
            GITHUB_PATH=path_sink, GITHUB_ENV=env_sink)
        parser = SimpleNamespace(add_argument=lambda *a, **kw: None,
            parse_args=lambda: SimpleNamespace(tool="llvm"))
        mocked = {
            "Path": FakePath,
            "argparse": SimpleNamespace(ArgumentParser=lambda: parser),
            "hosted": lambda: None,
            "sys": SimpleNamespace(platform="linux", version_info=(3, 15, 3), stderr=fake_stderr),
            "os": SimpleNamespace(environ=env),
            "tempfile": SimpleNamespace(gettempdir=lambda: temp, mkdtemp=lambda **kw: root),
            "shutil": SimpleNamespace(disk_usage=lambda p: SimpleNamespace(free=12 * tools.GIB)),
            "download_with_retry": lambda u, a, n, h: (a, download),
            "extract_tar": lambda archive, destination, tool: (FakePath(package), selected),
            "tool_version": lambda path, expected: version + " private-banner-sentinel",
            "subprocess": SimpleNamespace(run=self.fail_unexpected_subprocess),
        }
        stack = ExitStack()
        for key, obj in mocked.items():
            stack.enter_context(patch.object(tools, key, obj))
        stack.enter_context(patch.object(tools, "print", print_receipt, create=True))
        self.addCleanup(stack.close)
        return stack, package, binaries, events, files, printed, diagnostics

    def fail_unexpected_subprocess(self, *args, **kwargs):
        self.fail("The virtual main must not spawn a subprocess.")

    def test_main_success_routes_before_public_file_and_stdout(self):
        stack, package, binaries, events, files, printed, diagnostics = self.fixture()
        with stack:
            self.assertEqual(tools.cli_entrypoint(), 0)
        self.assertEqual(events, ["path", "env", "receipt", "stdout"])
        self.assertEqual(files["path"], binaries + "\n")
        self.assertEqual(files["env"], "FLITZFS_LLVM_ROOT=" + package + "\n" +
            "CC=" + binaries + "/clang\nCXX=" + binaries + "/clang++\n")
        self.assertEqual(len(printed), 1)
        self.assertEqual(diagnostics, [])
        public = json.loads(printed[0])
        self.assertEqual(json.loads(files["receipt"]), public)
        self.assertEqual(public["schema"], "flitzfs.hosted-tool-provision.public.v1")
        self.assertEqual(public["roles"], ["clang", "clang++", "ld.lld"])
        for marker in ("/fixture/", "private-banner-sentinel", "private-package-name"):
            self.assertNotIn(marker, files["receipt"])
            self.assertNotIn(marker, printed[0])

    def test_main_control_denial_is_sanitized_and_never_emits_success(self):
        for route, phase, expected_events in (
            ("path", "open", ["path", "stderr"]),
            ("env", "write", ["path", "env", "stderr"]),
            ("env", "close", ["path", "env", "stderr"]),
        ):
            with self.subTest(route=route, phase=phase):
                stack, package, binaries, events, files, printed, diagnostics = self.fixture((route, phase))
                with stack:
                    self.assertEqual(tools.cli_entrypoint(), 1)
                self.assertEqual(diagnostics, ["tool runner routing unavailable"])
                self.assertEqual(events, expected_events)
                self.assertNotIn("receipt", files)
                self.assertEqual(printed, [])
                if route == "env":
                    # PATH already succeeded; do not imply rollback or retry.
                    self.assertEqual(files["path"], binaries + "\n")
                else:
                    self.assertNotIn("path", files)
                if phase == "close":
                    self.assertEqual(files["env"], "FLITZFS_LLVM_ROOT=" + package + "\n" +
                        "CC=" + binaries + "/clang\nCXX=" + binaries + "/clang++" + "\n")
                else:
                    self.assertNotIn("env", files)


class ProvisioningTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.parent=Path(tempfile.mkdtemp(prefix="flitzfs-provision-tests-",
            dir=os.environ.get("RUNNER_TEMP",tempfile.gettempdir())))
    def fresh(self):
        return Path(tempfile.mkdtemp(prefix="case-",dir=self.parent))
    def test_paths(self):
        for name in ("../x","pkg/../../x","/x","C:x","pkg\\x","pkg/x\n"):
            with self.assertRaises(RuntimeError):tools.archive_name(name)
        self.assertEqual(tools.archive_name("./pkg/bin/tool"),"pkg/bin/tool")
        self.assertEqual(tools.link_target("pkg/bin/clang++","clang"),"pkg/bin/clang")
        with self.assertRaises(RuntimeError):tools.link_target("pkg/bin/x","../../../outside")
    def test_decoder_window_admission(self):
        magic=b"\x28\xb5\x2f\xfd"
        self.assertEqual(tools.zstd_window(magic+b"\x00\xa8"),2*tools.GIB)
        self.assertEqual(tools.zstd_window(magic+b"\x20\x10"),16)
        self.assertEqual(tools.zstd_window(magic+b"\x60\x00\x00"),256)
        for header in (magic+b"\x00\xb0",magic+b"\x08\x00",magic+b"\x60\x00",b"invalid"):
            with self.assertRaises(RuntimeError):tools.zstd_window(header)
    def test_selection_and_bounds(self):
        entries={
            "pkg/bin/clang++":dict(kind="symlink",size=0,target="clang"),
            "pkg/bin/clang":dict(kind="file",size=3),
            "pkg/bin/ld.lld":dict(kind="symlink",size=0,target="lld"),
            "pkg/bin/lld":dict(kind="file",size=4),
            "pkg/lib/libLLVM.so.23":dict(kind="file",size=9),
            "pkg/lib/clang/23/include/stdint.h":dict(kind="file",size=4),
            "pkg/lib/unneeded.a":dict(kind="file",size=tools.GIB),
        }
        selected,total=tools.choose(entries,"pkg","llvm")
        self.assertNotIn("pkg/lib/unneeded.a",selected);self.assertEqual(total,20)
        entries["pkg/bin/clang"]["size"]=tools.MAX_MEMBER+1
        with self.assertRaises(RuntimeError):tools.choose(entries,"pkg","llvm")
        entries["pkg/bin/clang"]["size"]=3
        entries["pkg/bin/clang++"]["target"]="/outside"
        with self.assertRaises(RuntimeError):tools.choose(entries,"pkg","llvm")
    def test_download_identity_and_no_clobber(self):
        root=self.fresh();payload=b"bounded official artifact surrogate"
        digest=hashlib.sha256(payload).hexdigest();target=root/"first"
        with patch.object(tools.urllib.request,"urlopen",return_value=Response(payload)):
            tools.download("https://github.com/vendor/example",target,len(payload),digest)
        self.assertEqual(target.read_bytes(),payload)
        with patch.object(tools.urllib.request,"urlopen",return_value=Response(payload)):
            with self.assertRaises(FileExistsError):
                tools.download("https://github.com/vendor/example",target,len(payload),digest)
        for count,expected in ((len(payload)-1,digest),(len(payload)+1,digest),(len(payload),"0"*64)):
            with patch.object(tools.urllib.request,"urlopen",return_value=Response(payload)):
                with self.assertRaises(RuntimeError):
                    tools.download("https://github.com/vendor/example",root/("bad-"+str(count)+expected[:2]),count,expected)
    def test_interrupted_download_retries_into_a_new_file(self):
        target=self.fresh()/"package.tar"
        url="https://github.com/vendor/example"
        payload=b"complete pinned data"
        digest=hashlib.sha256(payload).hexdigest()
        with (
            patch.object(tools.urllib.request,"urlopen",side_effect=[
                InterruptedResponse(payload[:8]),Response(payload)]) as request,
            patch.object(tools.time,"sleep") as pause,
        ):
            actual,receipt=tools.download_with_retry(url,target,len(payload),digest)
        self.assertEqual([call.args[0].full_url for call in request.call_args_list],[url,url])
        pause.assert_called_once_with(1)
        self.assertEqual(target.read_bytes(),payload[:8])
        self.assertEqual(actual.name,"package.attempt-2.tar")
        self.assertEqual(actual.read_bytes(),payload)
        self.assertEqual(receipt,dict(url=url,bytes=len(payload),sha256=digest,download_attempts=2))
    def test_interrupted_download_stops_at_attempt_limit(self):
        target=self.fresh()/"package.tar"
        with (
            patch.object(tools.urllib.request,"urlopen",side_effect=[
                URLError(ConnectionResetError()),InterruptedResponse(b"a"),InterruptedResponse(b"ab")]) as request,
            patch.object(tools.time,"sleep") as pause,
        ):
            with self.assertRaises(tools.TransferInterrupted):
                tools.download_with_retry("https://github.com/vendor/example",target,3,"0"*64)
        self.assertEqual(request.call_count,3)
        self.assertEqual([call.args for call in pause.call_args_list],[(1,),(2,)])
        self.assertEqual(target.read_bytes(),b"")
        self.assertEqual(target.with_stem("package.attempt-2").read_bytes(),b"a")
        self.assertEqual(target.with_stem("package.attempt-3").read_bytes(),b"ab")
    def test_retry_uses_the_same_transfer_deadline(self):
        target=self.fresh()/"package.tar"
        with (
            patch.object(tools.urllib.request,"urlopen",side_effect=ConnectionResetError()) as request,
            patch.object(tools.time,"monotonic",side_effect=[0,0,tools.DOWNLOAD_SECONDS-1]),
            patch.object(tools.time,"sleep") as pause,
        ):
            with self.assertRaises(tools.TransferInterrupted):
                tools.download_with_retry("https://github.com/vendor/example",target,3,"0"*64)
        request.assert_called_once()
        pause.assert_not_called()
        self.assertEqual(list(target.parent.iterdir()),[target])
    def test_download_retries_only_transport_interruptions(self):
        url="https://github.com/vendor/example"
        wrong_size=Response(b"xyz")
        wrong_size.headers["Content-Length"]="9"
        for behavior,exception in ((wrong_size,RuntimeError),(Response(b"xyz"),RuntimeError),
                (HTTPError(url,404,"missing",{},None),HTTPError)):
            target=self.fresh()/"package.tar"
            with patch.object(tools.urllib.request,"urlopen",side_effect=[behavior]) as request:
                with self.assertRaises(exception):
                    tools.download_with_retry(url,target,3,"0"*64)
            request.assert_called_once()
            self.assertFalse(target.with_stem("package.attempt-2").exists())
        with patch.object(tools.urllib.request,"urlopen",side_effect=ConnectionResetError()) as request:
            target.write_bytes(b"existing")
            with self.assertRaises(FileExistsError):
                tools.download_with_retry(url,target,3,"0"*64)
        request.assert_not_called()
        self.assertEqual(target.read_bytes(),b"existing")
    def test_tar_content_and_traversal(self):
        root=self.fresh();archive=root/"package.tar.gz"
        with tarfile.open(archive,"w:gz") as package:
            member=tarfile.TarInfo("pkg/bin/cmake");member.size=5;member.mode=0o755
            package.addfile(member,io.BytesIO(b"exact"))
        output,receipt=tools.extract_tar(archive,root/"out","cmake")
        self.assertEqual((output/"bin/cmake").read_bytes(),b"exact")
        self.assertEqual(receipt["extracted_bytes"],5)
        unsafe=root/"bad.tar.gz"
        with tarfile.open(unsafe,"w:gz") as package:
            member=tarfile.TarInfo("../outside");member.size=1;package.addfile(member,io.BytesIO(b"x"))
        with self.assertRaises(RuntimeError):tools.extract_tar(unsafe,root/"bad-out","cmake")
        self.assertFalse((root/"outside").exists())
        with self.assertRaises(FileExistsError):tools.extract_tar(archive,root/"out","cmake")
    @unittest.skipUnless(os.name=="posix","LLVM provisioning is Linux-only")
    def test_llvm_links_and_extraction_subset(self):
        root=self.fresh();archive=root/"llvm.tar.zst"
        with tarfile.open(archive,"w:zst") as package:
            for name,data in (("pkg/bin/clang",b"clang"),("pkg/lib/ignore.a",b"omitted")):
                member=tarfile.TarInfo(name);member.size=len(data);member.mode=0o755
                package.addfile(member,io.BytesIO(data))
            member=tarfile.TarInfo("pkg/bin/clang++");member.type=tarfile.SYMTYPE;member.linkname="clang"
            package.addfile(member)
        output,_=tools.extract_tar(archive,root/"out","llvm")
        self.assertEqual((output/"bin/clang++").read_bytes(),b"clang")
        self.assertFalse((output/"lib/ignore.a").exists())
        cycle=root/"cycle.tar.zst"
        with tarfile.open(cycle,"w:zst") as package:
            for name,target in (("pkg/bin/clang","clang++"),("pkg/bin/clang++","clang")):
                member=tarfile.TarInfo(name);member.type=tarfile.SYMTYPE;member.linkname=target;package.addfile(member)
        with self.assertRaises(RuntimeError):tools.extract_tar(cycle,root/"cycle-out","llvm")
    def test_zip_content_and_escape(self):
        root=self.fresh();archive=root/"package.zip"
        with zipfile.ZipFile(archive,"w") as package:package.writestr("pkg/bin/cmake.exe",b"exact")
        output,receipt=tools.extract_zip(archive,root/"out")
        self.assertEqual((output/"bin/cmake.exe").read_bytes(),b"exact")
        self.assertEqual(receipt["extracted_bytes"],5)
        archive=root/"bad.zip"
        with zipfile.ZipFile(archive,"w") as package:package.writestr("../outside",b"x")
        with self.assertRaises(RuntimeError):tools.extract_zip(archive,root/"bad-out")
        self.assertFalse((root/"outside").exists())

    def synthetic_cmake_zip(self,prefix="pkg/",reverse=False,after_module=None):
        root=self.fresh();archive=root/"kit.zip"
        rows=[("bin/cmake.exe",b"cmake 4.5.1"),("bin/ctest.exe",b"ctest 4.5.1"),
            ("share/cmake-4.5/Modules/CMakeCompilerABI.h",b"one\r\n")]
        with zipfile.ZipFile(archive,"x") as package:
            for name,data in (reversed(rows) if reverse else rows):
                package.writestr(prefix+name,data)
        if after_module is None:
            return tools.extract_zip(archive,root/"out")
        copy=tools.copy_exact
        def stage(source,target,*args,**kwargs):
            copy(source,target,*args,**kwargs)
            if target.name=="CMakeCompilerABI.h":
                after_module(target)
        with patch.object(tools,"copy_exact",stage):
            return tools.extract_zip(archive,root/"out")

    def test_windows_cmake_zip_inventory(self):
        expected=dict(schema="flitzfs.windows-cmake-files.v1",
            sha256="415e08cafa70eea9841d25a992a3814e0f2715601851266b5ffa712e132ff4ec")
        for prefix,reverse in (("pkg/",False),("",True)):
            with self.subTest(prefix=prefix):
                _,receipt=self.synthetic_cmake_zip(prefix,reverse)
                self.assertEqual(receipt.get("windows_cmake_files"),expected)

    def test_windows_cmake_zip_rejects_module_change(self):
        def change(path):
            with path.open("r+b") as file:
                self.assertEqual(file.read(6),b"one\r\n")
                file.seek(0)
                self.assertEqual(file.write(b"two\r\n"),5)
        with self.assertRaisesRegex(RuntimeError,"ZIP file digest mismatch"):
            self.synthetic_cmake_zip(after_module=change)

    def test_windows_cmake_zip_rejects_extra_file(self):
        def extra(path):
            with path.with_name("extra.txt").open("xb") as file:
                file.write(b"x")
        with self.assertRaisesRegex(RuntimeError,"unexpected ZIP output"):
            self.synthetic_cmake_zip(after_module=extra)

    def test_windows_cmake_zip_rechecks_staged_pin(self):
        root=self.fresh();archive=root/"kit.zip"
        with zipfile.ZipFile(archive,"x") as package:
            package.writestr("pkg/bin/cmake.exe",b"exact")
        data=archive.read_bytes()
        with self.assertRaisesRegex(RuntimeError,"staged ZIP digest mismatch"):
            tools.extract_pinned_zip(archive,root/"refused",len(data),"0"*64)
        self.assertFalse((root/"refused").exists())
        _,receipt=tools.extract_pinned_zip(archive,root/"ok",len(data),hashlib.sha256(data).hexdigest())
        self.assertEqual(receipt["extracted_bytes"],5)

if __name__=="__main__":
    unittest.main()
