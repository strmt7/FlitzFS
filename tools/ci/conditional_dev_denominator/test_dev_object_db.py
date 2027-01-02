"""Pure invented compile DB controls; no real CMake/compiler or files."""
import unittest
from dev_object_db import *
ROOT="/repo/FlitzFS";BUILD="/private/build";PRIVATE="/private/object";CXX=("/usr/bin/clang++-22",)
def sample(mode):
    r=selected(mode,ROOT,BUILD)
    a=[CXX[0],*["-I"+x for x in r["includes"]],*r["flags"],"-o",r["output"],"-c",r["src"]]
    return {"directory":BUILD,"command":shlex.join(a),"file":r["src"],"output":BUILD+"/"+r["output"]}
class DevObjectDB(unittest.TestCase):
    def accept(self,mode,row=None):
        row=sample(mode)if row is None else row
        e,n=compile_db(wire([row]),ROOT,BUILD,mode,CXX)
        self.assertEqual(n,1);self.assertEqual(e["argv"],shlex.split(row["command"]))
        return e
    def reject(self,mode,row,reason):
        with self.assertRaisesRegex(Refuse,"^"+reason+"$"):
            compile_db(wire([row]),ROOT,BUILD,mode,CXX)
    def test_clean_original_absolute_source_output(self):
        r=sample("clean-dev");e=self.accept("clean-dev",r)
        self.assertEqual(e["output"],"CMakeFiles/flitzfs_clean_file_dev.dir/repo/FlitzFS/src/clean_file_dev_linux.cpp.o")
        for compiler in ("/usr/lib/llvm-22/bin/clang++","/usr/lib/llvm-22/bin/clang","/usr/lib/llvm-22/bin/clang-22"):
            r=sample("clean-dev");a=shlex.split(r["command"]);a[0]=compiler;r["command"]=shlex.join(a)
            e,n=compile_db(wire([r]),ROOT,BUILD,"clean-dev",(CXX[0],compiler))
            self.assertEqual((e["argv"],n),(a,1))
    def test_compat_original_off(self):
        e=self.accept("compat-read");self.assertNotIn("-DFLITZFS_COMPAT_MIGRATE",e["argv"])
    def test_compat_original_on(self):
        e=self.accept("compat-migrate");self.assertIn("-DFLITZFS_COMPAT_MIGRATE",e["argv"])
    def test_compat_no_cross_flags(self):
        self.reject("compat-read",sample("compat-migrate"),"db-flags");self.reject("compat-migrate",sample("compat-read"),"db-flags")
    def test_forged_hash_or_short_output(self):
        r=sample("clean-dev");r["output"]=BUILD+"/CMakeFiles/flitzfs_clean_file_dev.dir/abc.o"
        self.reject("clean-dev",r,"db-foreign-selected")
    def test_lexical_parent_output_rejected(self):
        r=sample("compat-read");r["output"]=BUILD+"/CMakeFiles/flitzfs_compat_fixture.dir/__/packed_inode_compatibility.cpp.o"
        self.reject("compat-read",r,"db-foreign-selected")
    def test_wrong_command_absolute_o_rejected(self):
        r=sample("clean-dev");a=shlex.split(r["command"]);a[-3]=r["output"];r["command"]=shlex.join(a)
        self.reject("clean-dev",r,"db-argv")
    def test_wrong_source_and_directory(self):
        for k,v in (("directory","/other"),("file",ROOT+"/clean_product/../src/clean_file_dev_linux.cpp")):
            r=sample("clean-dev");r[k]=v;self.reject("clean-dev",r,"db-source")
        for bad in ("/usr/bin/clang++-23","/usr/bin/other++","/usr+/bin/clang++-22","/usr//bin/clang++-22","/usr/bin/../bin/clang++"):
            r=sample("clean-dev");a=shlex.split(r["command"]);a[0]=bad;r["command"]=shlex.join(a)
            with self.assertRaisesRegex(Refuse,"^db-compiler$"):
                compile_db(wire([r]),ROOT,BUILD,"clean-dev",(bad,))
        r=sample("clean-dev");a=shlex.split(r["command"]);a[0]="/usr/lib/llvm-22/bin/clang++";r["command"]=shlex.join(a)
        self.reject("clean-dev",r,"db-argv")
    def test_wrong_standard_warning(self):
        for a,b in (("-std=c++20","-std=gnu++20"),("-Werror","-Wno-error"),("-O1","-O3")):
            r=sample("clean-dev");r["command"]=r["command"].replace(a,b);self.reject("clean-dev",r,"db-flags")
    def test_wrong_include_order(self):
        r=sample("compat-read");a=shlex.split(r["command"]);a[1],a[2]=a[2],a[1];r["command"]=shlex.join(a)
        self.reject("compat-read",r,"db-includes")
    def test_unknown_macro_and_extra_flag(self):
        for x in ("-DFLITZFS_COMPAT_MIGRATE=0","-include /foreign","-fno-coverage-mapping"):
            r=sample("compat-read");r["command"]=r["command"].replace(" -o "," "+x+" -o ");self.reject("compat-read",r,"db-flags")
    def test_duplicate_and_missing_selected(self):
        r=sample("clean-dev")
        for rows,reason in (([r,r],"db-duplicate"),([dict(r,file="/other/foreign.cpp",output="/other/x.o")],"db-missing")):
            with self.assertRaisesRegex(Refuse,"^"+reason+"$"):
                compile_db(wire(rows),ROOT,BUILD,"clean-dev",CXX)
    def test_distinct_unrelated_row_no_execution(self):
        r=sample("clean-dev");foreign=dict(r,file="/other/foreign.cpp",output="/other/x.o",command="unrelated not executed")
        e,n=compile_db(wire([foreign,r]),ROOT,BUILD,"clean-dev",CXX);self.assertEqual(n,2);self.assertEqual(e["tu"],"src/clean_file_dev_linux.cpp")
    def test_repin_wrong_vector_rejected(self):
        e=self.accept("compat-migrate");e["argv"][1]="-I/foreign";e["argvPin4"]=pin(wire(e["argv"]))
        with self.assertRaisesRegex(Refuse,"^db-includes$"):object_vector(e,ROOT,BUILD,PRIVATE,"compat-migrate",CXX)
    def test_private_transform_no_other_change(self):
        e=self.accept("clean-dev");a=object_vector(e,ROOT,BUILD,PRIVATE,"clean-dev",CXX)
        self.assertEqual(a[:-9],e["argv"][:-4]);self.assertEqual(a[-9],"-MMD")
        self.assertEqual(a[-8:],["-MF",PRIVATE+"/compiled.d","-MT",PRIVATE+"/compiled.o","-o",PRIVATE+"/compiled.o","-c",ROOT+"/src/clean_file_dev_linux.cpp"])
