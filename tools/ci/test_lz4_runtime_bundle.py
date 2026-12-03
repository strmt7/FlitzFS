#!/usr/bin/env python3
"""CPU-only staging boundary regressions, restricted to private temporary fixtures."""
import hashlib
import io
import json
from pathlib import Path
import tempfile
import unittest
from unittest.mock import patch
from stage_hip_worker_bundle import stage as stage_worker_bundle
from stage_lz4_runtime_bundle import ordinary, stage

class BundleTests(unittest.TestCase):
    def setUp(self):
        self.temp=tempfile.TemporaryDirectory(prefix="flitzfs-lz4-bundle-")
        self.addCleanup(self.temp.cleanup)
        self.root=Path(self.temp.name)
        self.module=self.root/"candidate.dll";self.module.write_bytes(b"private module fixture")
        self.obj=self.root/"candidate.obj";self.obj.write_bytes(b"qualified object fixture")
        self.proof=self.root/"coverage.json"
        self.record=dict(control_commit="a"*40,complete=True,object_inspected=True,
            physical_inputs_unchanged=True,variant="bounded-native-wave-entry",
            gpu_executed=False,module_loaded=False,synthetic_compile_target="gfx1100",
            offload_target_ids=["hip-amdgcn-amd-amdhsa--gfx1100"],entry_object=dict(complete=True),
            runtime_target_fixture=True,compile_targets=["gfx1100"],
            entry_objects={"gfx1100":dict(complete=True,architecture="gfx1100",loaded=False,executed=False,
                symbols=["flitzfs_candidate_lz4_wave32","flitzfs_candidate_lz4_wave64"])},
            object=dict(bytes=self.obj.stat().st_size,sha256=hashlib.sha256(self.obj.read_bytes()).hexdigest()))
        self.save()
        self.imports=patch("stage_lz4_runtime_bundle.pe_import_names",
            return_value=(["amdhip64_7.dll","kernel32.dll"],[]))
        self.exports=patch("stage_lz4_runtime_bundle.pe_function_exports",
            return_value={"flitzfs_candidate_lz4_api"})
        self.import_mock=self.imports.start();self.addCleanup(self.imports.stop)
        self.export_mock=self.exports.start();self.addCleanup(self.exports.stop)
    def save(self):
        self.proof.write_text(json.dumps(self.record),encoding="utf-8")
    def run_stage(self):
        return stage(self.module,self.obj,self.proof,self.root/"hip-lz4",
            self.root/"bundle.hpp",self.root/"receipt.json","amdhip64_7.dll","a"*40)
    def rejected(self):
        with self.assertRaises((ValueError,RuntimeError,OSError)):
            self.run_stage()
    def test_pins_complete_copy_and_exact_coverage(self):
        before=self.module.read_bytes(),self.obj.read_bytes(),self.proof.read_bytes()
        result=self.run_stage()
        self.assertEqual((self.root/"hip-lz4/flitzfs_rocm_lz4_candidate.dll").read_bytes(),before[0])
        self.assertEqual(result["coverage"]["targets"][0]["wave_mask"],1)
        self.assertFalse(result["runtime_shipped"])
        self.assertFalse(result["module_loaded"])
        self.assertIn(hashlib.sha256(before[0]).hexdigest(),(self.root/"bundle.hpp").read_text())
        self.assertEqual(before,(self.module.read_bytes(),self.obj.read_bytes(),self.proof.read_bytes()))
    def uniform_stage(self):
        return stage(self.module,self.obj,self.proof,self.root/"hip-uniform-lz4",
            self.root/"uniform.hpp",self.root/"uniform.json","amdhip64_7.dll","a"*40,uniform=True)
    def uniform_proof(self):
        self.record["entry_objects"]["gfx1100"]["uniform_symbols"]=[
            "flitzfs_uniform_lz4_wave32","flitzfs_uniform_lz4_wave64"]
        self.export_mock.return_value={"flitzfs_uniform_lz4_kernel_api"};self.save()
    def test_uniform_copy_has_distinct_getter_namespace_and_layout(self):
        self.uniform_proof();result=self.uniform_stage()
        self.assertEqual(result["layout_version"],2);self.assertEqual(result["layout_bytes"],80)
        self.assertEqual(result["getter"],"flitzfs_uniform_lz4_kernel_api")
        self.assertEqual((self.root/"hip-uniform-lz4/flitzfs_rocm_uniform_lz4_candidate.dll").read_bytes(),
            self.module.read_bytes())
        self.assertIn("namespace flitzfs::hip_uniform_lz4_bundle",(self.root/"uniform.hpp").read_text())
        self.assertEqual(result["coverage"]["targets"][0]["wave_mask"],1)
        self.assertFalse(result["gpu_executed"]);self.assertFalse(result["module_loaded"])
    def test_uniform_missing_native_symbols_refuses_before_output(self):
        self.export_mock.return_value={"flitzfs_uniform_lz4_kernel_api"}
        with self.assertRaises((ValueError,RuntimeError)):self.uniform_stage()
        self.assertFalse((self.root/"hip-uniform-lz4").exists())
    def test_uniform_legacy_getter_cannot_supply_new_profile(self):
        self.uniform_proof();self.export_mock.return_value={"flitzfs_candidate_lz4_api"}
        with self.assertRaises((ValueError,RuntimeError)):self.uniform_stage()
        self.assertFalse((self.root/"hip-uniform-lz4").exists())
    def test_uniform_getter_cannot_supply_legacy_profile(self):
        self.uniform_proof();self.rejected()
    def test_wrong_source_lease(self):
        self.record["control_commit"]="b"*40;self.save();self.rejected()
    def test_changed_object(self):
        self.obj.write_bytes(b"other object fixture");self.rejected()
    def test_unqualified_target(self):
        self.record["compile_targets"]=["gfx1201"];self.save();self.rejected()
    def test_missing_or_extra_images(self):
        self.record["offload_target_ids"].append("hip-amdgcn-amd-amdhsa--gfx1201")
        self.save();self.rejected()
    def test_unconfirmed_native_metadata(self):
        self.record["entry_objects"]["gfx1100"]["complete"]=False;self.save();self.rejected()
    def test_previously_loaded_or_incomplete_object(self):
        self.record["module_loaded"]=True;self.save();self.rejected()
    def test_unexpected_import(self):
        self.import_mock.return_value=(["amdhip64_7.dll","other.dll"],[]);self.rejected()
    def test_delayed_import(self):
        self.import_mock.return_value=(["amdhip64_7.dll"],["kernel32.dll"]);self.rejected()
    def test_missing_or_extra_getter(self):
        self.export_mock.return_value={"flitzfs_candidate_lz4_api","unexpected"};self.rejected()
    def test_exclusive_output_collision_preserves_existing_bytes(self):
        header=self.root/"bundle.hpp";header.write_bytes(b"preserve")
        self.rejected();self.assertEqual(header.read_bytes(),b"preserve")
        self.assertFalse((self.root/"hip-lz4").exists())
    def test_hardlinked_source_rejected(self):
        import os
        alias=self.root/"alias.dll";os.link(self.module,alias);self.rejected()

    def test_compression_input_growth_cannot_extend_the_bounded_read(self):
        measured=self.module.stat().st_size
        data=self.module.read_bytes()+b"growth"
        source=io.BytesIO(data)
        read=source.read

        def exact_read(size=-1):
            self.assertEqual(size,measured+1)
            return read(size)

        source.read=exact_read
        with patch.object(Path,"open",return_value=source), \
             self.assertRaisesRegex(RuntimeError,"input changed"):
            ordinary(self.module,measured)

    def test_worker_staging_never_copies_beyond_verified_dll_size(self):
        kernel=self.root/"kernel.dll"
        with kernel.open("xb") as output:
            output.write(b"kernel fixture")
        original=self.module.read_bytes()
        output=self.root/"worker-bundle"
        header=self.root/"worker-bundle.hpp"
        real_open=Path.open
        reads=0

        def open_source(path,mode="r",*args,**kwargs):
            nonlocal reads
            if path==self.module and mode=="rb":
                reads+=1
                if reads==2:
                    return io.BytesIO(original+b"growth")
            return real_open(path,mode,*args,**kwargs)

        with patch.object(Path,"open",open_source), \
             patch("stage_hip_worker_bundle.system_directory",return_value=self.root), \
             patch("stage_hip_worker_bundle.pe_import_names",return_value=([],[])), \
             self.assertRaises(RuntimeError) as failure:
            stage_worker_bundle(self.module,kernel,output,header)
        self.assertEqual((output/self.module.name).read_bytes(),original)
        self.assertFalse(header.exists())
        self.assertIn("source grew during copy",str(failure.exception))

if __name__=="__main__":
    unittest.main()

