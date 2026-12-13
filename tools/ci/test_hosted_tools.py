#!/usr/bin/env python3
"""Owned archive/provisioning safety regressions, no real tools run."""
import hashlib
import io
import os
from pathlib import Path
import tarfile
import tempfile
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
