"""CPU-only admission/retention checks for private offline compression assets."""
import copy
import hashlib
import io
from pathlib import Path
import tempfile
import unittest
from unittest.mock import patch
from hipcomp_lz4_entry import ASSETS, source_assets, stage_entry, unchanged

REPO=Path(__file__).resolve().parents[2]

def observe_reads(target, requests, append=b""):
    real_open=Path.open

    class Reader(io.BufferedReader):
        def read(self, size=-1):
            requests.append(size)
            return super().read(size)

        def readinto(self, buffer):
            requests.append(len(buffer))
            return super().readinto(buffer)

    def open_path(path, mode="r", *args, **kwargs):
        if path==target and mode=="rb":
            if append:
                with real_open(path,"ab") as stream:
                    stream.write(append)
            return Reader(real_open(path,mode,buffering=0))
        return real_open(path,mode,*args,**kwargs)

    return patch.object(Path,"open",open_path)


class EntryAssets(unittest.TestCase):
    def fixture(self,name):
        root=Path(name).resolve()
        (root/"src/lowlevel").mkdir(parents=True)
        return root

    def test_actual_canonical_assets(self):
        from qualify_hipcomp_candidate import git
        values=source_assets(REPO)
        self.assertEqual(len(values),7)
        self.assertEqual([row["path"] for row in values],[row["path"] for row in ASSETS])
        layout=next(row for row in values if row["path"]=="include/flitzfs/gpu_lz4_uniform.hpp")
        canonical=git(REPO,"show","HEAD:"+layout["path"])
        self.assertEqual(layout["body"],canonical)
        self.assertEqual(layout["bytes"],len(canonical))
        self.assertEqual(layout["sha256"],hashlib.sha256(canonical).hexdigest())
        self.assertEqual(sum(row["bytes"] for row in values if row is not layout),10355)

    def test_uncommitted_layout_change_is_refused(self):
        from qualify_warp_sync import regular

        def changed(path, root, limit):
            raw=regular(path,root,limit)
            return raw+b" // changed" if path.name=="gpu_lz4_uniform.hpp" else raw

        with patch("qualify_warp_sync.regular",changed),self.assertRaisesRegex(ValueError,"source identity"):
            source_assets(REPO)

    def test_new_staging_and_exact_records(self):
        with tempfile.TemporaryDirectory(prefix="flitzfs-lz4-entry-") as name:
            root=self.fixture(name)
            entry,records,proof=stage_entry(REPO,root,[],68*1024)
            self.assertEqual(entry,root/ASSETS[-1]["target"])
            self.assertEqual(len(records),7)
            for spec in source_assets(REPO):
                self.assertEqual((root/spec["target"]).read_bytes(),spec["body"])
            unchanged(REPO,proof)

    def test_complete_budget_rejects_before_writes(self):
        with tempfile.TemporaryDirectory(prefix="flitzfs-lz4-entry-") as name:
            root=self.fixture(name)
            for extra in (-1,True,16*1024*1024):
                with self.assertRaises(ValueError):
                    stage_entry(REPO,root,[],extra)
            self.assertFalse(any((root/row["target"]).exists() for row in ASSETS))

    def test_both_collision_positions_preserve_existing_bytes(self):
        for spec in ASSETS:
            with tempfile.TemporaryDirectory(prefix="flitzfs-lz4-entry-") as name:
                root=self.fixture(name)
                path=root/spec["target"]
                path.write_bytes(b"sentinel")
                with self.assertRaises(ValueError):
                    stage_entry(REPO,root,[],0)
                self.assertEqual(path.read_bytes(),b"sentinel")
                for other in ASSETS:
                    if other is not spec:self.assertFalse((root/other["target"]).exists())

    def test_manifest_alias_rejects_before_writes(self):
        with tempfile.TemporaryDirectory(prefix="flitzfs-lz4-entry-") as name:
            root=self.fixture(name)
            with self.assertRaises(ValueError):
                stage_entry(REPO,root,[dict(target=ASSETS[0]["target"].upper(),bytes=1)],0)
            self.assertFalse(any((root/row["target"]).exists() for row in ASSETS))

    def test_partial_failure_retains_only_new_private_input(self):
        with tempfile.TemporaryDirectory(prefix="flitzfs-lz4-entry-") as name:
            root=self.fixture(name)
            real_open=Path.open
            def fail_second(path,*args,**kwargs):
                if path==root/ASSETS[1]["target"] and args and args[0]=="xb":
                    raise OSError("synthetic second exclusive-create failure")
                return real_open(path,*args,**kwargs)
            with patch.object(Path,"open",fail_second):
                with self.assertRaises(OSError):
                    stage_entry(REPO,root,[],0)
            self.assertEqual((root/ASSETS[0]["target"]).read_bytes(),source_assets(REPO)[0]["body"])
            self.assertFalse((root/ASSETS[1]["target"]).exists())

    def test_control_observation_must_remain_identical(self):
        values=source_assets(REPO)
        proof=[{key:value for key,value in row.items() if key!="body"} for row in values]
        changed=copy.deepcopy(proof)
        changed[0]["physical"]["physical_bytes"]+=1
        with self.assertRaises(ValueError):unchanged(REPO,changed)

    def test_staged_copy_growth_reads_only_the_admitted_bytes_and_one(self):
        with tempfile.TemporaryDirectory(prefix="flitzfs-lz4-entry-") as name:
            root=self.fixture(name)
            first=ASSETS[0]
            target=root/first["target"]
            requests=[]
            with observe_reads(target,requests,append=b"growth"):
                with self.assertRaises(ValueError):stage_entry(REPO,root,[],0)
            self.assertEqual(requests,[first["bytes"]+1])
            self.assertEqual(target.read_bytes(),source_assets(REPO)[0]["body"]+b"growth")
            self.assertFalse((root/ASSETS[1]["target"]).exists())


class DeviceObjectAdmission(unittest.TestCase):
    def fixture(self,name,image=None):
        root=Path(name).resolve()
        obj=root/"fixture.obj"
        prefix=b"outside-before"
        image=image if image is not None else b"\x7fELF\x02\x01"+b"synthetic-image"
        obj.write_bytes(prefix+image+b"outside-after")
        line="hip-amdgcn-amd-amdhsa--gfx1100\tfile://"+str(obj)+"#offset="+str(len(prefix))+"&size="+str(len(image))
        return root,obj,image,line

    def reader(self,mode="ok"):
        def run(bounds,arguments,report,name,seconds):
            header="Format: elf64-amdgpu\nMachine: EM_AMDGPU\nFlags [\n  EF_AMDGPU_MACH_AMDGCN_GFX1100 (0x41)\n]\n"
            symbols=("  Name: flitzfs_candidate_lz4_wave32 (1)\n  Name: flitzfs_candidate_lz4_wave64 (2)\n"
                     "  Name: flitzfs_uniform_lz4_wave32 (3)\n  Name: flitzfs_uniform_lz4_wave64 (4)\n")
            if mode=="wrong-target":header=header.replace("GFX1100","GFX1201")
            if mode=="arch":header="Format: elf64-x86-64\nMachine: EM_X86_64\n"
            if mode=="missing":symbols=symbols.splitlines()[0]+"\n"
            if mode=="missing-uniform":symbols="\n".join(symbols.splitlines()[:2])+"\n"
            if mode=="duplicate":symbols+=symbols
            return dict(stdout=header if "--file-header" in arguments else symbols,
                        stderr="warning" if mode=="warning" else "",
                        output_truncated=mode=="truncated")
        return run

    def inspect(self,root,obj,line,mode="ok"):
        from hipcomp_lz4_entry import inspect_entry_object
        from qualify_hipcomp_candidate import admit_offload_images
        metadata=f"host-x86_64-pc-windows-msvc-\tfile://{obj}#offset=0&size=0\n{line}"
        image=admit_offload_images(metadata,str(obj),obj.stat().st_size)["gfx1100"]
        report=dict(commands=[])
        with patch("qualify_rocm_sdk.run",self.reader(mode)):
            inspect_entry_object(None,root/"unused-reader.exe",obj,root,(image.offset,image.size),report)
        return report

    def test_exact_selected_bytes_and_native_symbols(self):
        with tempfile.TemporaryDirectory(prefix="flitzfs-lz4-device-") as name:
            root,obj,image,line=self.fixture(name)
            result=self.inspect(root,obj,line)
            self.assertEqual((root/"bounded-entry-device.elf").read_bytes(),image)
            self.assertTrue(result["entry_object"]["complete"])
            self.assertFalse(result["entry_object"]["loaded"])
            self.assertFalse(result["entry_object"]["executed"])

    def test_feature_qualified_target_uses_the_admitted_image(self):
        with tempfile.TemporaryDirectory(prefix="flitzfs-lz4-device-") as name:
            root,obj,image,line=self.fixture(name)
            target=line.replace("hip-amdgcn", "hipv4-amdgcn").replace("gfx1100\t", "gfx1100:xnack-\t")
            result=self.inspect(root,obj,target)["entry_object"]
            self.assertTrue(result["complete"])
            self.assertEqual((root/"bounded-entry-device.elf").read_bytes(),image)

    def test_final_device_image_verification_uses_the_admitted_extent(self):
        with tempfile.TemporaryDirectory(prefix="flitzfs-lz4-device-") as name:
            root,obj,image,line=self.fixture(name)
            output=root/"bounded-entry-device.elf"
            requests=[]
            with observe_reads(output,requests):
                self.assertTrue(self.inspect(root,obj,line)["entry_object"]["complete"])
            self.assertEqual(requests,[len(image)+1])
            self.assertEqual(output.read_bytes(),image)

    def test_absent_duplicate_or_outside_image_rejects(self):
        for mode in ("absent","duplicate","offset","size","zero"):
            with self.subTest(mode=mode),tempfile.TemporaryDirectory(prefix="flitzfs-lz4-device-") as name:
                root,obj,image,line=self.fixture(name)
                if mode=="absent":line="unrelated"
                elif mode=="duplicate":line+="\n"+line
                elif mode=="offset":line=line.split("#offset=")[0]+"#offset=999999999&size=1"
                elif mode=="size":line=line.split("&size=")[0]+"&size=16777217"
                elif mode=="zero":line=line.split("&size=")[0]+"&size=0"
                with self.assertRaisesRegex(RuntimeError,"candidate offload target"):
                    self.inspect(root,obj,line)
                self.assertFalse((root/"bounded-entry-device.elf").exists())

    def test_non_ELF_or_short_image_rejects(self):
        for image in (b"not-device-ELF",b"\x7fELF",b"\x7fELF\x01\x01"):
            with tempfile.TemporaryDirectory(prefix="flitzfs-lz4-device-") as name:
                root,obj,_,line=self.fixture(name,image)
                with self.assertRaises(ValueError):self.inspect(root,obj,line)
                self.assertFalse((root/"bounded-entry-device.elf").exists())

    def test_native_arch_symbol_warning_and_truncation_refusals(self):
        for mode in ("arch","wrong-target","missing","missing-uniform","duplicate","warning","truncated"):
            with tempfile.TemporaryDirectory(prefix="flitzfs-lz4-device-") as name:
                root,obj,image,line=self.fixture(name)
                with self.assertRaises(ValueError):self.inspect(root,obj,line,mode)
                self.assertEqual((root/"bounded-entry-device.elf").read_bytes(),image)

    def test_existing_output_preserved(self):
        with tempfile.TemporaryDirectory(prefix="flitzfs-lz4-device-") as name:
            root,obj,image,line=self.fixture(name)
            output=root/"bounded-entry-device.elf";output.write_bytes(b"sentinel")
            with self.assertRaises(FileExistsError):self.inspect(root,obj,line)
            self.assertEqual(output.read_bytes(),b"sentinel")

if __name__=="__main__":unittest.main()

