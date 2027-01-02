"""Invented command/geometry controls only; no CMake or compiler subprocess."""
import copy
import unittest
from conditional_object_db import Refuse,compile_db,object_vector,variants,wire,pin

ROOT="/invented/repo"
BUILD="/invented/build"
CXX=("/usr/bin/clang++-22",)
PRIVATE="/invented/private"

def rows(mode,thread=False):
    result=[]
    for v in variants(mode):
        flags=["-I"+ROOT+"/"+p for p in v["includes"]]+[
            "-fprofile-instr-generate","-fcoverage-mapping","-O1","-std=gnu++20"]
        if thread:flags.append("-pthread")
        src=ROOT+"/"+v["tu"];op=v["output"]
        result.append({"directory":BUILD,"command":" ".join([CXX[0],*flags,"-o",op,"-c",src]),
                       "file":src,"output":BUILD+"/"+op})
    return result

def unrelated():
    return {"directory":BUILD,"command":"unrelated unused command","file":ROOT+"/src/unrelated.cpp",
            "output":BUILD+"/CMakeFiles/unrelated.dir/src/unrelated.cpp.o"}

class ConditionalObjectDb(unittest.TestCase):
    def test_01_exact_legacy_three_and_unrelated(self):
        rr=rows("legacy")
        actual,n=compile_db(wire([unrelated(),rr[2],rr[0],rr[1]]),ROOT,BUILD,"legacy",CXX)
        self.assertEqual(n,4)
        self.assertEqual([x["target"] for x in actual],[x["target"] for x in variants("legacy")])
        self.assertEqual([x["argv"] for x in actual],[x["command"].split()for x in rr])
        self.assertEqual([x["argvPin4"]for x in actual],[pin(wire(x["command"].split()))for x in rr])
    def test_02_all_fourteen_block_flags(self):
        for th in (False,True):
            a,n=compile_db(wire(rows("block",th)),ROOT,BUILD,"block",CXX)
            self.assertEqual(n,14)
            self.assertTrue(all(x["threadsFlag"] is th for x in a))
            self.assertEqual([v["includes"] for v in variants("block")],
                             [["src","tests","include"]]*11+[["src"]]*3)
    def test_03_exact_alias_compiler_and_split_include(self):
        rr=rows("legacy");alt="/usr/lib/llvm-22/bin/clang++"
        rr[0]["command"]=rr[0]["command"].replace(CXX[0],alt).replace("-I"+ROOT+"/src","-I "+ROOT+"/src")
        aa,_=compile_db(wire(rr),ROOT,BUILD,"legacy",(CXX[0],alt))
        self.assertEqual(aa[0]["argv"],rr[0]["command"].split())
    def test_04_roster_missing_duplicate_and_wrong_mode(self):
        r=rows("legacy")
        for bad in (r[:-1],r+[r[0]],[]):
            with self.assertRaises(Refuse):compile_db(wire(bad),ROOT,BUILD,"legacy",CXX)
        # Another original target's bounded row is not a selected legacy TU.
        a,n=compile_db(wire(r+rows("block")[:1]),ROOT,BUILD,"legacy",CXX)
        self.assertEqual((len(a),n),(3,4))
        with self.assertRaises(Refuse):compile_db(wire(r),ROOT,BUILD,"block",CXX)
    def test_05_foreign_selected_output_and_source_aliases(self):
        r=rows("legacy");a=r[0];op=variants("legacy")[0]["output"]
        for row in ({**a,"output":"/foreign/"+op},{**a,"output":BUILD+"/"+op.replace(".cpp.o",".other.o")},
                    {**a,"output":BUILD+"/"+op.replace("CMakeFiles/","other/")},
                    {**unrelated(),"file":a["file"]},{**unrelated(),"file":ROOT+"/tests/../tests/"+a["file"].split("/")[-1]},
                    {**unrelated(),"output":BUILD+"/"+op.replace(".cpp.o",".other.o")}):
            with self.assertRaises(Refuse):compile_db(wire(r+[row]),ROOT,BUILD,"legacy",CXX)
    def test_06_exact_generated_output_wire(self):
        r=rows("legacy");a=r[0];op=variants("legacy")[0]["output"]
        for change in ({"output":op},{"output":"/foreign/"+op},{"command":a["command"].replace(op,BUILD+"/"+op)},
                       {"command":a["command"].replace(op,op.replace("/tests/","/./tests/"))},
                       {"command":a["command"].replace(op,op.replace("/tests/","/other/../tests/"))}):
            with self.assertRaises(Refuse):compile_db(wire([{**a,**change},*r[1:]]),ROOT,BUILD,"legacy",CXX)
    def test_07_exact_source_directory_compiler(self):
        r=rows("legacy");a=r[0]
        for c in ({"file":a["file"].replace("/repo/","/other/")},{"directory":"/foreign/build"},
                  {"command":a["command"].replace(CXX[0],"/foreign/clang++")},
                  {"command":a["command"].replace(a["file"],a["file"].replace("/tests/","/./tests/"))}):
            with self.assertRaises(Refuse):compile_db(wire([{**a,**c},*r[1:]]),ROOT,BUILD,"legacy",CXX)
    def test_08_wrong_flags_and_shell_tokens(self):
        r=rows("legacy");a=r[0];cmd=a["command"]
        for k,v in (("-fcoverage-mapping",""),("-O1","-O3"),("-std=gnu++20","-std=c++20"),
                    (" -o "," -DUNREVIEWED=1 -o "),(" -o "," -pthread -o "),
                    (" -o "," @opaque -o "),(" -o "," ; -o "),(" -o "," -Xclang -o "),
                    (" -o "," -fcoverage-mapping -o "),("-I"+ROOT+"/src","-I/foreign/src")):
            with self.assertRaises(Refuse):compile_db(wire([{**a,"command":cmd.replace(k,v)},*r[1:]]),ROOT,BUILD,"legacy",CXX)
    def test_09_include_order_and_extra_missing(self):
        r=rows("block");a=r[0];cmd=a["command"];first="-I"+ROOT+"/src";second="-I"+ROOT+"/tests"
        for c in (cmd.replace(first+" "+second,second+" "+first),cmd.replace(first,""),
                  cmd.replace(first,first+" "+first),cmd.replace(" -o "," -I"+ROOT+"/third_party -o ")):
            with self.assertRaises(Refuse):compile_db(wire([{**a,"command":c},*r[1:]]),ROOT,BUILD,"block",CXX)
    def test_10_unrelated_structure_and_duplicate(self):
        r=rows("legacy");o=unrelated()
        for bad in (r+[o,o],r+[{**o,"extra":"x"}],r+[{**o,"command":False}],r+[{**o,"file":"x\n"}],
                    r+[{**o,"directory":""}]):
            with self.assertRaises(Refuse):compile_db(wire(bad),ROOT,BUILD,"legacy",CXX)
        with self.assertRaises(Refuse):compile_db(b'[{"directory":"a","directory":"b"}]',ROOT,BUILD,"legacy",CXX)
        with self.assertRaises(Refuse):compile_db(b'[NaN]',ROOT,BUILD,"legacy",CXX)
    def test_11_exact_vector_only_owned_output_change(self):
        r=rows("legacy");a,_=compile_db(wire(r),ROOT,BUILD,"legacy",CXX)
        x=object_vector(a[0],ROOT,BUILD,PRIVATE,"legacy",CXX)
        self.assertEqual(x,[*a[0]["argv"][:-4],"-MMD","-MF",PRIVATE+"/compiled.d",
                            "-MT",PRIVATE+"/compiled.o","-o",PRIVATE+"/compiled.o","-c",a[0]["argv"][-1]])
    def test_12_forged_vector_repin_refused(self):
        a,_=compile_db(wire(rows("legacy")),ROOT,BUILD,"legacy",CXX)
        for token in ("-DUNREVIEWED=1","-pthread","-fcoverage-mapping","@opaque"):
            v=copy.deepcopy(a[0]);v["argv"].insert(-4,token);v["argvPin4"]=pin(wire(v["argv"]))
            with self.assertRaises(Refuse):object_vector(v,ROOT,BUILD,PRIVATE,"legacy",CXX)
        v=copy.deepcopy(a[0]);v["argv"][1]="-I/foreign/src";v["argvPin4"]=pin(wire(v["argv"]))
        with self.assertRaises(Refuse):object_vector(v,ROOT,BUILD,PRIVATE,"legacy",CXX)
    def test_13_vector_scope_path_and_pin_refused(self):
        a,_=compile_db(wire(rows("legacy")),ROOT,BUILD,"legacy",CXX)
        for path in (ROOT,ROOT+"/owned",BUILD,BUILD+"/owned","/invented/../private","/","relative"):
            with self.assertRaises(Refuse):object_vector(a[0],ROOT,BUILD,path,"legacy",CXX)
        for k,v in (("tu","tests/unrelated.cpp"),("output",BUILD+"/foreign"),("argvPin4",[]),
                    ("threadsFlag",0),("flagsPin4",[]),("includesPin4",[])):
            with self.assertRaises(Refuse):object_vector({**a[0],k:v},ROOT,BUILD,PRIVATE,"legacy",CXX)
    def test_14_input_types_roots_and_compiler(self):
        r=wire(rows("legacy"))
        for raw in (None,"text",b"",b"{}",b"["+b" "*100):
            with self.assertRaises(Refuse):compile_db(raw,ROOT,BUILD,"legacy",CXX)
        for root,build,cxx in ((ROOT,ROOT,CXX),(ROOT,ROOT+"/inside",CXX),("relative",BUILD,CXX),
                              (ROOT,BUILD,()),(ROOT,BUILD,(CXX[0],CXX[0])),(ROOT,BUILD,("/wrong/../clang",))):
            with self.assertRaises(Refuse):compile_db(r,root,build,"legacy",cxx)

if __name__=="__main__":
    unittest.main()
