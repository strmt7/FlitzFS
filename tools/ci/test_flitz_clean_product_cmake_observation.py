"""Synthetic exact-shape controls, no CMake/build/tool/process/OS operation."""
from copy import deepcopy
from dataclasses import replace
from hashlib import sha256
import json
import unittest

import flitz_clean_product_cmake_observation as m

W = "/private/clean-cmake"
S = W + "/source"
P = S + "/clean_product"
B = W + "/build"
C = W + "/llvm/bin/clang++"
CM = W + "/cmake/bin/cmake"
CT = W + "/cmake/bin/ctest"
CP = W + "/cmake/bin/cpack"
SHARE = W + "/cmake/share/cmake-4.5"
NAMES = ("flitzfs_clean_core", "flitzfs_clean_core_contract", "flitzfs_clean_file_dev")
FILES = ("src/clean_file_core.cpp", "tests/test_clean_file_core.cpp", "src/clean_file_dev_linux.cpp")
TYPES = ("STATIC_LIBRARY", "EXECUTABLE", "EXECUTABLE")
ART = ("libflitzfs_clean_core.a", "flitzfs_clean_core_contract", "flitzfs_clean_file_dev")
IDS = ("opaque-core::@a12", "opaque-contract::@b34", "opaque-dev::@c56")
OBJECTS = tuple("CMakeFiles/" + n + ".dir/private/clean-cmake/source/" + f + ".o" for n, f in zip(NAMES, FILES))
HEADER_ROLE = "/usr/include/example-header"
CM_STOCK = SHARE + "/Modules/CMakeDetermineSystem.cmake"
GEN = B + "/CMakeFiles/4.5.2/"
SYS_NAMES = ("make", "ld", "ar", "ranlib", "nm", "objdump", "strip", "readelf", "objcopy")
SYS_PATHS = ("/usr/bin/make", "/usr/bin/x86_64-linux-gnu-ld", "/usr/bin/x86_64-linux-gnu-ar",
             "/usr/bin/x86_64-linux-gnu-ranlib", "/usr/bin/x86_64-linux-gnu-nm",
             "/usr/bin/x86_64-linux-gnu-objdump", "/usr/bin/x86_64-linux-gnu-strip",
             "/usr/bin/x86_64-linux-gnu-readelf", "/usr/bin/x86_64-linux-gnu-objcopy")
FLAGS = "-O3 -DNDEBUG -std=c++20 -Wall -Wextra -Wpedantic -Werror -Wconversion -Wsign-conversion -Wshadow"
INDEX = "index-2026-12-28T00-00-00.json"
DIR = "directory-0.json"
CD = "codemodel-v2-test.json"
TC = "toolchains-v1-test.json"
CF = "cmakeFiles-v1-test.json"
CA = "cache-v2-test.json"
TR = ("target-core.json", "target-contract.json", "target-dev.json")
MARK = ("FLITZFS_CLEAN_CORE_LINK_OK candidates=1 records=2 verified_ranges=5 "
        "refused=9 legacy_link=NO native=NO authority=UNASSESSED product=NO")
OWNER = 1001


def raw(value):
    return json.dumps(value, separators=(",", ":"), ensure_ascii=True).encode("ascii") + b"\n"


def v(major, minor):
    return {"major": major, "minor": minor}


def profile():
    return m.Profile(W, tuple(zip(SYS_NAMES, SYS_PATHS)),
                     (("CMAKE_CXX_COMPILER_AR", W + "/llvm/bin/llvm-ar"),),
                     ("/usr/include", W + "/llvm/lib/clang/23/include"),
                     ("/usr/lib", "/lib"), ("stdc++", "m", "gcc_s", "c", "gcc_s"),
                     ("C", "M", "c++", "cc", "cpp", "cxx", "mm", "CPP"),
                     (CM_STOCK,), (HEADER_ROLE,))


def graph(command=None, line=None, absolute=False):
    if command is None:
        return {"commands": [], "files": [], "nodes": []}
    return {"commands": [command], "files": [P + "/CMakeLists.txt" if absolute else "CMakeLists.txt"],
            "nodes": [{"file": 0}, {"file": 0, "command": 0, "line": line, "parent": 0}]}


def target(i):
    n, src, typ, art = NAMES[i], FILES[i], TYPES[i], ART[i]
    node = {
        "codemodelVersion": v(2, 12), "name": n, "id": IDS[i], "type": typ,
        "paths": {"source": ".", "build": "."}, "nameOnDisk": art,
        "artifacts": [{"path": art}],
        "backtraceGraph": graph("add_library" if i == 0 else "add_executable", (25, 29, 38)[i]),
        "backtrace": 1,
        "sources": [{"path": S + "/" + src, "compileGroupIndex": 0, "sourceGroupIndex": 0,
                     "backtrace": 1, "backtraces": [1]}],
        "sourceGroups": [{"name": "Source Files", "sourceIndexes": [0]}],
        "compileGroups": [{"sourceIndexes": [0], "language": "CXX", "languageStandard": {"standard": "20"},
                           "compileCommandFragments": [{"fragment": x} for x in
                            ("-O3 -DNDEBUG", "-std=c++20", "-Wall -Wextra -Wpedantic -Werror",
                             "-Wconversion -Wsign-conversion -Wshadow")],
                           "includes": [{"path": S + "/src"}]}],
    }
    if i == 0:
        node["archive"] = {"commandFragments": [{"role": "flags", "fragment": ""}]}
        node["interfaceIncludes"] = [{"path": S + "/src"}]
    else:
        node["dependencies"] = [{"id": IDS[0]}]
        node["linkLibraries"] = [{"id": IDS[0]}]
        node["compileDependencies"] = [{"id": IDS[0]}]
        node["link"] = {"language": "CXX", "commandFragments": [
            {"role": "flags", "fragment": "-O3 -DNDEBUG"},
            {"role": "libraries", "fragment": "libflitzfs_clean_core.a"}]}
    return node


def cache():
    values = {
        "CMAKE_BUILD_TYPE": "Release", "CMAKE_CXX_COMPILER": C,
        "CMAKE_EXPORT_COMPILE_COMMANDS": "ON", "CMAKE_CXX_STANDARD": "20",
        "CMAKE_CXX_STANDARD_REQUIRED": "ON", "CMAKE_CXX_EXTENSIONS": "OFF",
        "CMAKE_CXX_SCAN_FOR_MODULES": "OFF", "CMAKE_CXX_FLAGS": "",
        "CMAKE_CXX_FLAGS_RELEASE": "-O3 -DNDEBUG", "CMAKE_INTERMEDIATE_DIR_STRATEGY": "FULL",
        "CMAKE_OBJECT_PATH_MAX": "1024", "CMAKE_FIND_USE_PACKAGE_REGISTRY": "OFF",
        "CMAKE_FIND_USE_SYSTEM_PACKAGE_REGISTRY": "OFF", "CMAKE_INSTALL_PREFIX": W + "/unused-install",
        "CMAKE_HOME_DIRECTORY": P, "CMAKE_CACHEFILE_DIR": B, "CMAKE_COMMAND": CM,
        "CMAKE_CTEST_COMMAND": CT, "CMAKE_ROOT": SHARE, "CMAKE_GENERATOR": "Unix Makefiles",
        "CMAKE_PROJECT_NAME": "FlitzFSCleanProductDevelopment",
        "FlitzFSCleanProductDevelopment_SOURCE_DIR": P,
        "FlitzFSCleanProductDevelopment_BINARY_DIR": B,
        "FlitzFSCleanProductDevelopment_IS_TOP_LEVEL": "ON",
        "CMAKE_MAKE_PROGRAM": SYS_PATHS[0], "CMAKE_LINKER": SYS_PATHS[1],
        "CMAKE_AR": SYS_PATHS[2], "CMAKE_RANLIB": SYS_PATHS[3],
        "CMAKE_NM": SYS_PATHS[4], "CMAKE_OBJDUMP": SYS_PATHS[5], "CMAKE_STRIP": SYS_PATHS[6],
        "CMAKE_READELF": SYS_PATHS[7], "CMAKE_OBJCOPY": SYS_PATHS[8],
        "CMAKE_CXX_COMPILER_AR": W + "/llvm/bin/llvm-ar",
        "CMAKE_CACHE_MAJOR_VERSION": "4", "CMAKE_CACHE_MINOR_VERSION": "5", "CMAKE_CACHE_PATCH_VERSION": "2",
        "CMAKE_CXX_FLAGS_DEBUG": "-g", "CMAKE_CXX_FLAGS_MINSIZEREL": "-Os -DNDEBUG",
        "CMAKE_CXX_FLAGS_RELWITHDEBINFO": "-O2 -g -DNDEBUG", "CMAKE_EXE_LINKER_FLAGS": "",
        "CMAKE_SKIP_RPATH": "NO", "CMAKE_DLLTOOL": "CMAKE_DLLTOOL-NOTFOUND",
    }
    return {"kind": "cache", "version": v(2, 0), "entries": [
        {"name": key, "type": "STRING", "value": val,
         "properties": [{"name": "HELPSTRING", "value": "Synthetic fixture"}]}
        for key, val in sorted(values.items())]}


def fixture_objects():
    references = [
        {"kind": k, "version": v(ma, mi), "jsonFile": f}
        for k, ma, mi, f in (("codemodel", 2, 12, CD), ("toolchains", 1, 1, TC),
                             ("cmakeFiles", 1, 1, CF), ("cache", 2, 0, CA))]
    return {
        INDEX: {"cmake": {"version": {"major": 4, "minor": 5, "patch": 2, "suffix": "",
                                      "string": "4.5.2", "isDirty": False},
                          "paths": {"cmake": CM, "ctest": CT, "cpack": CP, "root": SHARE},
                          "generator": {"name": "Unix Makefiles", "multiConfig": False}},
                "objects": deepcopy(references),
                "reply": {r["kind"] + "-v" + str(r["version"]["major"]): deepcopy(r) for r in references}},
        CD: {"kind": "codemodel", "version": v(2, 12), "paths": {"source": P, "build": B},
             "configurations": [{"name": "Release",
                "directories": [{"source": ".", "build": ".", "projectIndex": 0, "targetIndexes": [0, 1, 2],
                                 "minimumCMakeVersion": {"string": "3.22"}, "jsonFile": DIR}],
                "projects": [{"name": "FlitzFSCleanProductDevelopment", "directoryIndexes": [0],
                              "targetIndexes": [0, 1, 2]}],
                "targets": [{"name": n, "id": i, "directoryIndex": 0, "projectIndex": 0, "jsonFile": f}
                            for n, i, f in zip(NAMES, IDS, TR)],
                "abstractTargets": []}]},
        DIR: {"codemodelVersion": v(2, 12), "paths": {"source": ".", "build": "."},
              "installers": [], "backtraceGraph": graph()},
        TC: {"kind": "toolchains", "version": v(1, 1), "toolchains": [
            {"language": "CXX", "compiler": {"path": C, "id": "Clang", "version": "23.1.8",
                 "implicit": {"includeDirectories": ["/usr/include", W + "/llvm/lib/clang/23/include"],
                              "linkDirectories": ["/usr/lib", "/lib"],
                              "linkLibraries": ["stdc++", "m", "gcc_s", "c", "gcc_s"],
                              "linkFrameworkDirectories": []}},
             "sourceFileExtensions": ["C", "M", "c++", "cc", "cpp", "cxx", "mm", "CPP"]}]},
        CF: {"kind": "cmakeFiles", "version": v(1, 1), "paths": {"source": P, "build": B},
             "inputs": [{"path": "CMakeLists.txt"}, {"path": GEN + "CMakeSystem.cmake", "isGenerated": True},
                        {"path": GEN + "CMakeCXXCompiler.cmake", "isGenerated": True},
                        {"path": CM_STOCK, "isCMake": True, "isExternal": True}]},
        CA: cache(),
        **{f: target(i) for i, f in enumerate(TR)},
    }


def commands():
    return [{"directory": B, "file": S + "/" + f, "output": o,
             "command": C + " -I" + S + "/src " + FLAGS + " -o " + o + " -c " + S + "/" + f}
            for f, o in zip(FILES, OBJECTS)]


def testfile():
    c = P + "/CMakeLists.txt"
    return ("\n".join(("# CMake generated Testfile for ", "# Source directory: " + P,
          "# Build directory: " + B, "# ", "# Synthetic one test.", "# No extra directory.",
          'add_test("clean_core_contract" "' + B + "/" + ART[1] + '")',
          'set_tests_properties("clean_core_contract" PROPERTIES  LABELS "clean-product-development" '
          'RUN_SERIAL "TRUE" TIMEOUT "120" _CMAKE_TEST_BUILD_DEPENDS "' + B + "/" + ART[1] +
          '" _BACKTRACE_TRIPLES "' + c + ";32;add_test;" + c + ';0;")')) + "\n").encode("ascii")


def links():
    return {
        NAMES[0]: (SYS_PATHS[2] + " qc " + ART[0] + " " + OBJECTS[0] + "\n" +
                   SYS_PATHS[3] + " " + ART[0] + "\n").encode("ascii"),
        NAMES[1]: (C + " -O3 -DNDEBUG " + OBJECTS[1] + " -o " + ART[1] + " " + ART[0] + "\n").encode("ascii"),
        NAMES[2]: (C + " -O3 -DNDEBUG " + OBJECTS[2] + " -o " + ART[2] + " " + ART[0] + "\n").encode("ascii"),
    }


def bundle():
    return {f: raw(x) for f, x in fixture_objects().items()}, raw(commands()), testfile(), links()


def listing_obj():
    return {"kind": "ctestInfo", "version": v(1, 0), "backtraceGraph": graph("add_test", 32, True),
            "tests": [{"name": "clean_core_contract", "config": "Release", "backtrace": 1,
                      "command": [B + "/" + ART[1]],
                      "properties": [{"name": "LABELS", "value": ["clean-product-development"]},
                                     {"name": "RUN_SERIAL", "value": True},
                                     {"name": "TIMEOUT", "value": 120.0},
                                     {"name": "WORKING_DIRECTORY", "value": B}]}]}


def post_art():
    bodies = tuple(("synthetic-owned-artifact-" + str(i)).encode("ascii") for i in range(6))
    paths = tuple(B + "/" + f for o, a in zip(OBJECTS, ART) for f in (o, a))
    marks = tuple(m.ArtifactObservation(path, len(body), sha256(body).hexdigest(),
                                      21, 100 + i, OWNER, 0o100500 if i in (3, 5) else 0o100400,
                                      1, 1000000 + i, 2000000 + i)
                  for i, (path, body) in enumerate(zip(paths, bodies)))
    return marks, bodies[0]


def dependencies():
    return {n: (o + ": " + S + "/" + f + " " + S + "/src/clean_file_core.hpp \\\n" +
                S + "/src/clean_generation.hpp " + S + "/src/framed_prefix_block_research.hpp " +
                HEADER_ROLE + "\n").encode("ascii") for n, f, o in zip(NAMES, FILES, OBJECTS)}


def stdout():
    return ("Test project " + B + "\n"
            "1: Working Directory: " + B + "\n"
            "1: " + MARK + "\n"
            "1/1 Test #1: clean_core_contract ..........   Passed    0.02 sec\n"
            "100% tests passed, 0 tests failed out of 1\n").encode("ascii")


class ShapeTests(unittest.TestCase):
    def refusal(self, code, fn, *args):
        with self.assertRaises(m.Hold) as e:
            fn(*args)
        self.assertEqual(str(e.exception), code)

    def pre(self, p=None, b=None):
        return m.prebuild_shape(p or profile(), *(b or bundle()))

    def post(self, before=None, b=None, marks=None, dep=None, member=None, ar=None, listing=None):
        p = profile()
        b = b or bundle()
        marks0, member0 = post_art()
        return m.postbuild_shape(p, before or self.pre(), *b, marks or marks0, OWNER,
                                 dep or dependencies(), ar if ar is not None else b"clean_file_core.cpp.o\n",
                                 member if member is not None else member0,
                                 listing if listing is not None else raw(listing_obj()))

    def test_exact_shape(self):
        p = profile()
        b = bundle()
        pre = self.pre(p, b)
        self.assertEqual((pre.reply_files, pre.cmake_inputs, pre.stock_inputs, pre.cache_entries,
                          pre.targets, pre.translations, pre.test_definitions), (9, 4, 1, 43, 3, 3, 1))
        marks, _ = post_art()
        listing = raw(listing_obj())
        post = self.post(pre, b)
        self.assertEqual(post.stock_dependency_counts, (1, 1, 1))
        ready = m.test_ready_shape(p, post, *b, marks, OWNER, listing)
        result = m.test_result_shape(p, ready, marks, OWNER, stdout(), b"", 0)
        self.assertEqual(result, {"configured_targets": 3, "compiled_roles": 3, "listed_tests": 1,
                                  "marker_shape": 1, "contained_actual": "UNASSESSED", "native": "NO",
                                  "store": "NO", "product": "NO"})
        self.assertEqual(self.pre(p, b), pre)

    def test_json_refusals(self):
        controls = [
            ("JSON_DUPLICATE", b'{"a":1,"a":2}'),
            ("JSON_DEPTH", b"["*25 + b"0" + b"]"*25),
            ("JSON_NUMBER", b"NaN"), ("JSON_NUMBER", b"123456789012"),
            ("JSON_NUMBER", b"1e999"), ("JSON_TEXT", b'"\\ud800"'),
            ("JSON_UTF8", b"\xff"), ("JSON_SHAPE", b'{"a":'),
            ("JSON_EXTENT", b""), ("JSON_EXTENT", b" "* (m.MAX_JSON+1)),
        ]
        for code, body in controls:
            with self.subTest(code=code):
                self.refusal(code, m.json_body, body)

    def test_profile_refusals(self):
        p = profile()
        controls = [
            ("WORK_ROOT", replace(p, work="/private/../other")),
            ("WORK_ROOT", replace(p, work="/private/" + "a"*100)),
            ("SYSTEM_ROLES", replace(p, system_tools=p.system_tools[:-1])),
            ("SYSTEM_ROLES", replace(p, system_tools=(("make", "/tmp/make"), *p.system_tools[1:]))),
            ("SYSTEM_ROLES", replace(p, system_tools=(p.system_tools[0], ("ld", SYS_PATHS[0]), *p.system_tools[2:]))),
            ("AUX_ROLES", replace(p, auxiliary_tools=(("CMAKE_CXX_COMPILER_LAUNCHER", "/usr/bin/cc"),))),
            ("IMPLICIT_ROOT", replace(p, include_directories=("/owner/private",))),
            ("SOURCE_EXTENSIONS", replace(p, extensions=("c",))),
            ("CMAKE_INPUT_ROSTER", replace(p, cmake_inputs=("/tmp/Map.cmake",))),
            ("HEADER_ROSTER", replace(p, stock_headers=("/tmp/header",))),
        ]
        b = bundle()
        for code, bad in controls:
            with self.subTest(code=code):
                self.refusal(code, m.prebuild_shape, bad, *b)

    def test_index_and_graph_refusals(self):
        def mutate(role, fn):
            docs = fixture_objects()
            fn(docs[role])
            return {f: raw(x) for f, x in docs.items()}
        cases = [
            ("CMAKE_VERSION", INDEX, lambda x: x["cmake"]["version"].__setitem__("isDirty", True)),
            ("GENERATOR", INDEX, lambda x: x["cmake"]["generator"].__setitem__("multiConfig", 0)),
            ("INDEX_TOOL_PATHS", INDEX, lambda x: x["cmake"]["paths"].__setitem__("ctest", "/usr/bin/ctest")),
            ("QUERY_ROSTER", INDEX, lambda x: x["reply"].__setitem__("client-user", {})),
            ("INDEX_REFERENCE", INDEX, lambda x: x["reply"]["codemodel-v2"]["version"].__setitem__("minor", 11)),
            ("REPLY_NAME", INDEX, lambda x: x["reply"]["codemodel-v2"].__setitem__("jsonFile", "../other.json")),
            ("REPLY_ROSTER", INDEX, lambda x: x["reply"]["cache-v2"].__setitem__("jsonFile", CD)),
            ("INDEX_REFERENCE", INDEX, lambda x: x["objects"][0].__setitem__("jsonFile", TC)),
            ("CODEMODEL_ROOTS", CD, lambda x: x["paths"].__setitem__("source", S)),
            ("CONFIGURATION", CD, lambda x: x["configurations"][0].__setitem__("name", "Debug")),
            ("DIRECTORY", CD, lambda x: x["configurations"][0]["directories"].append({})),
            ("PROJECT", CD, lambda x: x["configurations"][0]["projects"][0].__setitem__("name", "legacy")),
            ("DIRECTORY", CD, lambda x: x["configurations"][0]["directories"][0].__setitem__("targetIndexes", [False, 1, 2])),
            ("ABSTRACT_TARGET", CD, lambda x: x["configurations"][0]["abstractTargets"].append({})),
            ("TARGET_ROSTER", CD, lambda x: x["configurations"][0]["targets"].append({})),
            ("TARGET_REFERENCE", CD, lambda x: x["configurations"][0]["targets"][1].__setitem__("id", IDS[0])),
            ("INSTALLER", DIR, lambda x: x["installers"].append({"type": "code"})),
            ("TARGET_SHAPE", TR[0], lambda x: x.__setitem__("imported", True)),
            ("TARGET_TYPE", TR[0], lambda x: x.__setitem__("type", "SHARED_LIBRARY")),
            ("ARTIFACT_PATH", TR[1], lambda x: x["artifacts"][0].__setitem__("path", "/tmp/program")),
            ("TARGET_SOURCE", TR[2], lambda x: x["sources"][0].__setitem__("path", S + "/src/legacy.cpp")),
            ("TARGET_SOURCE", TR[0], lambda x: x["sources"][0].__setitem__("isGenerated", True)),
            ("SOURCE_GROUP", TR[1], lambda x: x["sources"][0].__setitem__("compileGroupIndex", True)),
            ("TRACE_CYCLE", TR[0], lambda x: x["backtraceGraph"]["nodes"][0].__setitem__("parent", 1)),
            ("TRACE_LINE", TR[0], lambda x: x["backtraceGraph"]["nodes"][1].__setitem__("line", 24)),
            ("COMPILE_INCLUDE", TR[1], lambda x: x["compileGroups"][0]["includes"].append({"path": "/tmp/vendor"})),
            ("COMPILE_FLAGS", TR[0], lambda x: x["compileGroups"][0]["compileCommandFragments"][0].__setitem__("fragment", "-O0")),
            ("COMPILE_FLAGS", TR[0], lambda x: x["compileGroups"][0]["compileCommandFragments"].append({"fragment": "-flto"})),
            ("DEPENDENCY", TR[1], lambda x: x["dependencies"][0].__setitem__("id", IDS[2])),
            ("LINK_LIBRARY", TR[2], lambda x: x["link"]["commandFragments"][1].__setitem__("fragment", "libWinFSP.a")),
            ("LINK_PLAN", TR[1], lambda x: x["link"].__setitem__("lto", True)),
            ("ARCHIVE_PLAN", TR[0], lambda x: x["archive"]["commandFragments"][0].__setitem__("fragment", "-bad")),
            ("TARGET_SHAPE", TR[1], lambda x: x.__setitem__("launchers", [{"command": "/tmp/wrapper"}])),
            ("COMPILER_PATH", TC, lambda x: x["toolchains"][0]["compiler"].__setitem__("path", "/usr/bin/c++")),
            ("TOOLCHAIN", TC, lambda x: x["toolchains"].append({"language": "C"})),
            ("IMPLICIT_INCLUDES", TC, lambda x: x["toolchains"][0]["compiler"]["implicit"]["includeDirectories"].append("/tmp/include")),
            ("CMAKE_INPUT_EXTERNAL", CF, lambda x: x["inputs"][3].__setitem__("path", "/tmp/module.cmake")),
            ("CMAKE_INPUT_GENERATED", CF, lambda x: x["inputs"][1].__setitem__("isExternal", True)),
            ("CMAKE_INPUT_DUPLICATE", CF, lambda x: x["inputs"].append(deepcopy(x["inputs"][0]))),
            ("FILE_API_ROLE", CF, lambda x: x.__setitem__("globsDependent", [])),
            ("CACHE_KEY", CA, lambda x: x["entries"].append({"name": "CMAKE_CXX_COMPILER_LAUNCHER", "type": "STRING", "value": "/tmp/ccache"})),
            ("CACHE_VALUE", CA, lambda x: next(r for r in x["entries"] if r["name"] == "CMAKE_CXX_STANDARD").__setitem__("value", "23")),
            ("CACHE_CLOSURE", CA, lambda x: x.__setitem__("entries", [r for r in x["entries"] if r["name"] != "CMAKE_HOME_DIRECTORY"])),
            ("CACHE_ENTRY", CA, lambda x: x["entries"].append(deepcopy(x["entries"][0]))),
        ]
        _, db, tf, ls = bundle()
        for code, role, edit in cases:
            with self.subTest(code=code, role=role):
                self.refusal(code, m.prebuild_shape, profile(), mutate(role, edit), db, tf, ls)
        replies, db, tf, ls = bundle()
        replies["error-new.json"] = b"{}"
        self.refusal("REPLY_ROSTER", m.prebuild_shape, profile(), replies, db, tf, ls)

    def test_command_and_testfile_refusals(self):
        replies, db, tf, ls = bundle()
        cmds = [
            ("COMPILE_DB", lambda x: x.append(deepcopy(x[0]))),
            ("COMPILE_DB_SOURCE", lambda x: x[1].__setitem__("file", x[0]["file"])),
            ("COMPILE_DB_OUTPUT", lambda x: x[0].__setitem__("output", OBJECTS[1])),
            ("COMPILE_DB_ARGV", lambda x: x[0].__setitem__("command", "/usr/bin/cc " + x[0]["command"])),
            ("COMPILE_DB_ARGV", lambda x: x[0].__setitem__("command", x[0]["command"] + ";echo")),
            ("COMPILE_DB_FLAGS", lambda x: x[0].__setitem__("command", x[0]["command"] + " @rsp")),
            ("COMPILE_DB_FLAGS", lambda x: x[0].__setitem__("command", x[0]["command"].replace("-Wshadow ", ""))),
            ("COMPILE_DB_ARGV", lambda x: x[0].__setitem__("command", x[0]["command"] + " -o other")),
        ]
        for code, edit in cmds:
            x = commands()
            edit(x)
            self.refusal(code, m.prebuild_shape, profile(), replies, raw(x), tf, ls)
        static = [
            ("TESTFILE_HEADER", tf + b"include(foo)\n"),
            ("TESTFILE_COMMAND", tf.replace(b'add_test("clean_core_contract"', b'add_test("other"')),
            ("TESTFILE_COMMAND", tf.replace((B + "/" + ART[1]).encode(), b"/tmp/program", 1)),
            ("TESTFILE_PROPERTIES", tf.replace(b'RUN_SERIAL "TRUE"', b'RUN_SERIAL "FALSE"')),
            ("TESTFILE_PROPERTIES", tf.replace(b'TIMEOUT "120"', b'TIMEOUT "120" TIMEOUT "120"')),
            ("TESTFILE_PROPERTIES", tf.replace(b"_CMAKE_TEST_BUILD_DEPENDS", b"FIXTURES_SETUP")),
            ("TESTFILE_PROPERTIES", tf.replace(b";32;add_test;", b";33;add_test;")),
            ("TESTFILE_PROPERTIES", tf.replace(b'LABELS "clean-product-development"', b'LABELS "' + bytes([36]) + b'{OWNER}"')),
        ]
        for code, bad in static:
            self.refusal(code, m.prebuild_shape, profile(), replies, db, bad, ls)
        for code, role, new in (
                ("ARCHIVE_SCRIPT", NAMES[0], ls[NAMES[0]].replace(b" qc ", b" qP ")),
                ("ARCHIVE_SCRIPT", NAMES[0], ls[NAMES[0]] + b"rm -f other\n"),
                ("LINK_SCRIPT", NAMES[1], ls[NAMES[1]].replace(ART[0].encode(), b"libvendor.a")),
                ("LINK_SCRIPT", NAMES[2], ls[NAMES[2]].replace(C.encode(), b"/usr/bin/c++"))):
            changed = dict(ls)
            changed[role] = new
            self.refusal(code, m.prebuild_shape, profile(), replies, db, tf, changed)

    def test_postbuild_and_listing_refusals(self):
        p = profile()
        b = bundle()
        pre = self.pre(p, b)
        marks, member = post_art()
        dep = dependencies()
        valid_listing = raw(listing_obj())

        def post(bodies=b, records=marks, deps=dep, roster=b"clean_file_core.cpp.o\n",
                 core=member, listing=valid_listing):
            return m.postbuild_shape(p, pre, *bodies, records, OWNER, deps, roster, core, listing)

        r, db, tf, ls = b
        self.refusal("PHASE_REGENERATION", post, (r, db + b" ", tf, ls))
        records = (
            ("ARTIFACT_ROSTER", marks[:-1]),
            ("ARTIFACT_ID", (marks[0], replace(marks[1], dev=marks[0].dev, ino=marks[0].ino), *marks[2:])),
            ("ARTIFACT_LINKS", (replace(marks[0], nlink=2), *marks[1:])),
            ("ARTIFACT_MODE", (replace(marks[0], mode=0o100622), *marks[1:])),
            ("ARTIFACT_MODE", (replace(marks[0], mode=0o104400), *marks[1:])),
            ("ARTIFACT_EXECUTABLE", (*marks[:3], replace(marks[3], mode=0o100400), *marks[4:])),
            ("ARTIFACT_OWNER", (replace(marks[0], uid=0), *marks[1:])),
            ("ARTIFACT_PIN", (replace(marks[0], sha256="0"*64), *marks[1:])),
        )
        for code, records0 in records:
            self.refusal(code, post, b, records0)
        for code, bad_dep in (
            ("DEPENDENCY_CLOSURE", dep[NAMES[0]].replace((S + "/src/clean_generation.hpp ").encode(), b"")),
            ("DEPENDENCY_PATH", dep[NAMES[0]].replace(HEADER_ROLE.encode(), b"/tmp/evil.hpp")),
            ("DEPENDENCY_TARGET", dep[NAMES[0]].replace(OBJECTS[0].encode(), OBJECTS[1].encode())),
            ("DEPENDENCY_NAMES", dep[NAMES[0]].replace(HEADER_ROLE.encode(), (HEADER_ROLE+" "+HEADER_ROLE).encode()))):
            altered = dict(dep)
            altered[NAMES[0]] = bad_dep
            self.refusal(code, post, b, marks, altered)
        self.refusal("ARCHIVE_ROSTER", post, b, marks, dep, b"clean_file_core.cpp.o\nextra.o\n")
        self.refusal("ARCHIVE_MEMBER", post, b, marks, dep, b"clean_file_core.cpp.o\n", b"wrong")
        listings = [
            ("LISTING_TEST", lambda x: x["tests"][0].pop("command")),
            ("LISTING_COMMAND", lambda x: x["tests"][0]["command"].append("--other")),
            ("LISTING_COMMAND", lambda x: x["tests"][0].__setitem__("command", [B + "/" + ART[2]])),
            ("LISTING_ROSTER", lambda x: x["tests"].append(deepcopy(x["tests"][0]))),
            ("LISTING_SERIAL", lambda x: x["tests"][0]["properties"][1].__setitem__("value", 1)),
            ("LISTING_TIMEOUT", lambda x: x["tests"][0]["properties"][2].__setitem__("value", True)),
            ("LISTING_DIRECTORY", lambda x: x["tests"][0]["properties"][3].__setitem__("value", S)),
            ("LISTING_PROPERTIES", lambda x: x["tests"][0]["properties"][3].__setitem__("name", "SKIP_RETURN_CODE")),
            ("LISTING_PROPERTY", lambda x: x["tests"][0]["properties"][3].__setitem__("name", "LABELS")),
            ("LISTING_CONFIG", lambda x: x["tests"][0].__setitem__("config", "Debug")),
        ]
        for code, edit in listings:
            o = listing_obj()
            edit(o)
            self.refusal(code, post, b, marks, dep, b"clean_file_core.cpp.o\n", member, raw(o))

    def test_ready_and_result_refusals(self):
        p = profile()
        b = bundle()
        post = self.post()
        marks, _ = post_art()
        listing = raw(listing_obj())
        ready = m.test_ready_shape(p, post, *b, marks, OWNER, listing)
        changed = (replace(marks[0], ctime_ns=marks[0].ctime_ns+1), *marks[1:])
        self.refusal("PHASE_POSTBUILD", m.test_ready_shape, p, self.pre(), *b, marks, OWNER, listing)
        self.refusal("ARTIFACT_REPEAT", m.test_ready_shape, p, post, *b, changed, OWNER, listing)
        self.refusal("LISTING_REPEAT", m.test_ready_shape, p, post, *b, marks, OWNER, listing+b" ")
        self.refusal("PHASE_TEST_READY", m.test_result_shape, p, post, marks, OWNER, stdout(), b"", 0)
        self.refusal("ARTIFACT_REPEAT", m.test_result_shape, p, ready, changed, OWNER, stdout(), b"", 0)
        self.refusal("CTEST_EXIT", m.test_result_shape, p, ready, marks, OWNER, stdout(), b"", False)
        self.refusal("CTEST_EXIT", m.test_result_shape, p, ready, marks, OWNER, stdout(), b"", 78)
        self.refusal("CTEST_STDERR", m.test_result_shape, p, ready, marks, OWNER, stdout(), b"warning", 0)
        for code, body in (
            ("CTEST_MARKER", stdout().replace(MARK.encode(), b"other")),
            ("CTEST_MARKER", stdout() + b"1: " + MARK.encode() + b"\n"),
            ("CTEST_RESULT", stdout().replace(b"1/1 Test #1", b"1/2 Test #1")),
            ("CTEST_RESULT", stdout().replace(b"Passed", b"Failed")),
            ("CTEST_SUMMARY", stdout().replace(b"100% tests passed", b"0% tests passed")),
            ("CTEST_DIRECTORY", stdout().replace(("Working Directory: " + B).encode(), b"Working Directory: /tmp")),
            ("CTEST_OUTPUT", stdout() + b"\xff\n"),
        ):
            self.refusal(code, m.test_result_shape, p, ready, marks, OWNER, body, b"", 0)


if __name__ == "__main__":
    unittest.main(verbosity=2)
