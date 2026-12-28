"""Original inert shape verifier for the exact standalone clean-product build.

No process, filesystem, network, shell evaluation, tool acquisition or native
authority. All bodies and stock expectations must come from the separate held
owner. A matching synthetic shape is not proof of actual generation, build,
execution, containment, commercial rights or installation.
"""
from __future__ import annotations

from collections import Counter
from dataclasses import dataclass
from decimal import Decimal
from hashlib import sha256
import json
import re

MAX_JSON = 2 * 1024 * 1024
MAX_REPLY_TOTAL = 8 * 1024 * 1024
MAX_DEPTH = 24
MAX_VALUES = 32768
MAX_TEXT = 16384
MAX_STOCK_FILES = 20000
MAX_OUTPUT = 1024 * 1024
MAX_ARTIFACT = 128 * 1024 * 1024
PROJECT = "FlitzFSCleanProductDevelopment"
CORE = "flitzfs_clean_core"
CONTRACT = "flitzfs_clean_core_contract"
DEV = "flitzfs_clean_file_dev"
TARGETS = (
    (CORE, "STATIC_LIBRARY", "src/clean_file_core.cpp", "libflitzfs_clean_core.a", 25),
    (CONTRACT, "EXECUTABLE", "tests/test_clean_file_core.cpp", CONTRACT, 29),
    (DEV, "EXECUTABLE", "src/clean_file_dev_linux.cpp", DEV, 38),
)
HEADERS = ("src/clean_file_core.hpp", "src/clean_generation.hpp", "src/framed_prefix_block_research.hpp")
SYSTEM = ("make", "ld", "ar", "ranlib", "nm", "objdump", "strip", "readelf", "objcopy")
WARNINGS = ("-Wall", "-Wextra", "-Wpedantic", "-Werror", "-Wconversion", "-Wsign-conversion", "-Wshadow")
RELEASE = ("-O3", "-DNDEBUG")
FLAGS = (*RELEASE, "-std=c++20", *WARNINGS)
QUERIES = (("codemodel", 2, 12), ("toolchains", 1, 1), ("cmakeFiles", 1, 1), ("cache", 2, 0))
MARKER = ("FLITZFS_CLEAN_CORE_LINK_OK candidates=1 records=2 verified_ranges=5 "
          "refused=9 legacy_link=NO native=NO authority=UNASSESSED product=NO")
SHA = re.compile(r"[0-9a-f]{64}")
PATH_PART = re.compile(r"[A-Za-z0-9_+@=,.-]{1,160}")
TOKEN = re.compile(r"""(?:"([A-Za-z0-9_./+@=,:-]+)"|'([A-Za-z0-9_./+@=,:-]+)'|([A-Za-z0-9_./+@=,:-]+))""")
LEAF = re.compile(r"[A-Za-z0-9][A-Za-z0-9_.-]{0,191}[.]json")
IDENT = re.compile(r"[A-Za-z0-9_:@+.-]{1,256}")
TRACE_COMMANDS = {
    "add_library": (25,), "add_executable": (29, 38),
    "target_include_directories": (26,), "target_compile_features": (27,),
    "target_link_libraries": (30, 39), "set_target_properties": (43,),
    "target_compile_options": (47,), "add_test": (32,),
    "set_tests_properties": (33,),
}


class Hold(ValueError):
    """Finite shape refusal, never an exception carrying untrusted body text."""


def need(ok: bool, code: str) -> None:
    if not ok:
        raise Hold(code)


def obj(value, required=(), optional=(), code="OBJECT"):
    need(type(value) is dict, code)
    keys = set(value)
    need(set(required) <= keys <= set(required) | set(optional), code)
    return value


def arr(value, size=None, cap=256, code="ARRAY"):
    need(type(value) is list and len(value) <= cap, code)
    need(size is None or len(value) == size, code)
    return value


def integer(value, low=0, high=2**31 - 1, code="INTEGER"):
    need(type(value) is int and low <= value <= high, code)
    return value


def exact_int_list(value, expected, code):
    a = arr(value, len(expected), code=code)
    need(all(type(v) is int for v in a) and a == list(expected), code)


def literal(value, expected, code):
    need(type(value) is type(expected) and value == expected, code)


def json_body(raw: bytes):
    """Prebound nesting before stdlib decode; separate object/value limits."""
    need(type(raw) is bytes and 0 < len(raw) <= MAX_JSON, "JSON_EXTENT")
    try:
        text = raw.decode("utf-8", "strict")
    except UnicodeError:
        raise Hold("JSON_UTF8") from None
    depth = 0
    quoted = False
    escaped = False
    for ch in text:
        if quoted:
            if escaped:
                escaped = False
            elif ch == "\\":
                escaped = True
            elif ch == '"':
                quoted = False
        elif ch == '"':
            quoted = True
        elif ch in "[{":
            depth += 1
            need(depth <= MAX_DEPTH, "JSON_DEPTH")
        elif ch in "]}":
            depth -= 1
            need(depth >= 0, "JSON_DEPTH")
    need(not quoted and not escaped and depth == 0, "JSON_SHAPE")

    def unique(pairs):
        result = {}
        for key, value in pairs:
            need(key not in result, "JSON_DUPLICATE")
            result[key] = value
        return result

    def counted_int(token):
        need(len(token) <= 11, "JSON_NUMBER")
        n = int(token)
        need(abs(n) <= 2**31 - 1, "JSON_NUMBER")
        return n

    def counted_decimal(token):
        # CTest TIMEOUT may use JSON floating syntax. No huge exponent or
        # implicit float overflow. Values are still checked per schema.
        need(re.fullmatch(r"-?[0-9]{1,10}[.][0-9]{1,10}(?:[eE][+-]?[0-9]{1,2})?", token) is not None
             or re.fullmatch(r"-?[0-9]{1,10}[eE][+-]?[0-9]{1,2}", token) is not None, "JSON_NUMBER")
        n = Decimal(token)
        need(n.is_finite() and abs(n) <= 2**31 - 1, "JSON_NUMBER")
        return n

    def nonfinite(_):
        raise Hold("JSON_NUMBER")

    try:
        value = json.loads(text, object_pairs_hook=unique, parse_int=counted_int,
                           parse_float=counted_decimal, parse_constant=nonfinite)
    except Hold:
        raise
    except (ValueError, RecursionError, UnicodeError):
        raise Hold("JSON_SHAPE") from None
    stack = [value]
    seen = 0
    while stack:
        node = stack.pop()
        seen += 1
        need(seen <= MAX_VALUES, "JSON_VALUES")
        if type(node) is dict:
            need(len(node) <= 1024, "JSON_VALUES")
            stack.extend(node.keys())
            stack.extend(node.values())
        elif type(node) is list:
            need(len(node) <= 4096, "JSON_VALUES")
            stack.extend(node)
        elif type(node) is str:
            need(len(node) <= MAX_TEXT and "\0" not in node
                 and not any(0xD800 <= ord(c) <= 0xDFFF for c in node), "JSON_TEXT")
        else:
            need(type(node) in (int, bool, Decimal) or node is None, "JSON_SHAPE")
    return value


def abs_path(value, cap=1024, code="PATH"):
    need(type(value) is str and 1 < len(value) <= cap and value.startswith("/"), code)
    fields = value[1:].split("/")
    need(all(x not in ("", ".", "..") and PATH_PART.fullmatch(x) for x in fields), code)
    return value


def rel_path(value, cap=1024, code="PATH"):
    need(type(value) is str and 0 < len(value) <= cap and not value.startswith("/"), code)
    fields = value.split("/")
    need(all(x not in ("", ".", "..") and PATH_PART.fullmatch(x) for x in fields), code)
    return value


def below(value, root):
    return value.startswith(root + "/")


def role_path(value, base, expected, code):
    need(type(value) is str, code)
    path = abs_path(value, code=code) if value.startswith("/") else base + "/" + rel_path(value, code=code)
    need(path == expected, code)


def leaf(value, code="REPLY_NAME"):
    need(type(value) is str and LEAF.fullmatch(value) is not None and value not in (".", ".."), code)
    return value


def tokens(value, empty=False, code="SHELL_FRAGMENT"):
    """Subset of native shell format: literal safe tokens; never eval/shell."""
    need(type(value) is str and len(value) <= MAX_TEXT, code)
    rest = value.strip(" \t")
    need(rest or empty, code)
    result = []
    pos = 0
    while pos < len(rest):
        match = TOKEN.match(rest, pos)
        need(match is not None, code)
        result.append(next(x for x in match.groups() if x is not None))
        pos = match.end()
        if pos < len(rest):
            need(rest[pos] in " \t", code)
            while pos < len(rest) and rest[pos] in " \t":
                pos += 1
        need(len(result) <= 128, code)
    return tuple(result)


def profile_paths(values, cap, code, unique=True):
    need(type(values) is tuple and 0 < len(values) <= cap, code)
    for value in values:
        abs_path(value, code=code)
    need(not unique or len(set(values)) == len(values), code)
    return values


def owned_roster(values, cap, code):
    need(type(values) is tuple and 0 < len(values) <= cap, code)
    need(sum(len(x) if type(x) is str else MAX_REPLY_TOTAL for x in values) <= MAX_REPLY_TOTAL, code)
    profile_paths(values, cap, code)
    return frozenset(values)


@dataclass(frozen=True)
class Profile:
    """External expected values from separate exact tool/source owner.

    No self-derived expected lists from the File API bodies being checked.
    Paths are syntactic here, not evidence of actual file identity or safety.
    """
    work: str
    system_tools: tuple[tuple[str, str], ...]
    auxiliary_tools: tuple[tuple[str, str], ...]
    include_directories: tuple[str, ...]
    link_directories: tuple[str, ...]
    link_libraries: tuple[str, ...]
    extensions: tuple[str, ...]
    cmake_inputs: tuple[str, ...]
    stock_headers: tuple[str, ...]

    @property
    def source(self):
        return self.work + "/source"

    @property
    def project(self):
        return self.source + "/clean_product"

    @property
    def build(self):
        return self.work + "/build"

    @property
    def cmake(self):
        return self.work + "/cmake/bin/cmake"

    @property
    def ctest(self):
        return self.work + "/cmake/bin/ctest"

    @property
    def cpack(self):
        return self.work + "/cmake/bin/cpack"

    @property
    def cmake_share(self):
        return self.work + "/cmake/share/cmake-4.5"

    @property
    def compiler(self):
        # Alias and real target must be independently held by the parent.
        return self.work + "/llvm/bin/clang++"

    @property
    def contract(self):
        return self.build + "/" + CONTRACT


def profile_check(p):
    need(type(p) is Profile, "PROFILE")
    abs_path(p.work, cap=80, code="WORK_ROOT")
    need(type(p.system_tools) is tuple and len(p.system_tools) == len(SYSTEM), "SYSTEM_ROLES")
    for row, name in zip(p.system_tools, SYSTEM, strict=True):
        need(type(row) is tuple and len(row) == 2 and row[0] == name, "SYSTEM_ROLES")
        need(below(abs_path(row[1], code="SYSTEM_ROLES"), "/usr/bin"), "SYSTEM_ROLES")
    need(len(set(v for _, v in p.system_tools)) == len(SYSTEM), "SYSTEM_ROLES")
    need(type(p.auxiliary_tools) is tuple and len(p.auxiliary_tools) <= 8, "AUX_ROLES")
    seen = set()
    for row in p.auxiliary_tools:
        need(type(row) is tuple and len(row) == 2, "AUX_ROLES")
        name, path = row
        need(type(name) is str and name in ("CMAKE_ADDR2LINE", "CMAKE_DLLTOOL", "CMAKE_TAPI",
                                            "CMAKE_CXX_COMPILER_AR", "CMAKE_CXX_COMPILER_RANLIB",
                                            "CMAKE_UNAME", "CMAKE_LINKER_LINK") and name not in seen, "AUX_ROLES")
        seen.add(name)
        abs_path(path, code="AUX_ROLES")
        need(below(path, "/usr/bin") or below(path, p.work + "/llvm/bin"), "AUX_ROLES")
    profile_paths(p.include_directories, 64, "IMPLICIT_INCLUDES")
    profile_paths(p.link_directories, 64, "IMPLICIT_LINK_DIRS")
    for directory in (*p.include_directories, *p.link_directories):
        need(any(below(directory, x) or directory == x for x in
                 ("/usr/include", "/usr/lib", "/lib", "/usr/local/include", p.work + "/llvm/lib",
                  p.work + "/llvm/include")), "IMPLICIT_ROOT")
    need(type(p.link_libraries) is tuple and 0 < len(p.link_libraries) <= 32
         and all(type(x) is str and re.fullmatch(r"[A-Za-z0-9_+.-]{1,64}", x) for x in p.link_libraries),
         "IMPLICIT_LIBRARIES")
    need(type(p.extensions) is tuple and 0 < len(p.extensions) <= 32
         and all(type(x) is str and re.fullmatch(r"[A-Za-z0-9+]{1,8}", x) for x in p.extensions)
         and len(set(p.extensions)) == len(p.extensions) and "cpp" in p.extensions, "SOURCE_EXTENSIONS")
    for path in owned_roster(p.cmake_inputs, 2048, "CMAKE_INPUT_ROSTER"):
        need(below(path, p.cmake_share + "/Modules") and path.endswith(".cmake"), "CMAKE_INPUT_ROSTER")
    for path in owned_roster(p.stock_headers, MAX_STOCK_FILES, "HEADER_ROSTER"):
        need(any(below(path, x) for x in p.include_directories), "HEADER_ROSTER")


def profile_pin(p):
    # All fields are fixed strings/tuples. Length-delimited stable encoding.
    raw = json.dumps([p.work, p.system_tools, p.auxiliary_tools, p.include_directories,
                      p.link_directories, p.link_libraries, p.extensions, p.cmake_inputs, p.stock_headers],
                     ensure_ascii=True, separators=(",", ":")).encode("ascii")
    need(len(raw) <= MAX_REPLY_TOTAL * 2, "PROFILE_EXTENT")
    return sha256(raw).hexdigest()


def cmake_version(major, minor):
    return {"major": major, "minor": minor}


def check_version(value, major, minor, code):
    v = obj(value, ("major", "minor"), code=code)
    literal(v["major"], major, code)
    literal(v["minor"], minor, code)


def role_version(value, kind, major, minor, required, optional=()):
    o = obj(value, ("kind", "version", *required), optional, "FILE_API_ROLE")
    literal(o["kind"], kind, "FILE_API_ROLE")
    check_version(o["version"], major, minor, "FILE_API_VERSION")
    return o


def check_trace(value, p):
    b = obj(value, ("commands", "files", "nodes"), code="TRACE")
    commands = arr(b["commands"], cap=32, code="TRACE_COMMANDS")
    files = arr(b["files"], cap=8, code="TRACE_FILES")
    nodes = arr(b["nodes"], cap=128, code="TRACE_NODES")
    need(all(type(x) is str and x in TRACE_COMMANDS for x in commands)
         and len(set(commands)) == len(commands), "TRACE_COMMANDS")
    need(all(type(x) is str and x in ("CMakeLists.txt", p.project + "/CMakeLists.txt") for x in files)
         and len(set(files)) == len(files), "TRACE_FILES")
    for i, n in enumerate(nodes):
        obj(n, ("file",), ("command", "line", "parent"), "TRACE_NODE")
        integer(n["file"], high=len(files)-1, code="TRACE_FILE_INDEX")
        if "parent" in n:
            # Validate entire range first, then independently check acyclicity.
            integer(n["parent"], high=len(nodes)-1, code="TRACE_PARENT")
            need(n["parent"] != i, "TRACE_PARENT")
        if "command" in n:
            idx = integer(n["command"], high=len(commands)-1, code="TRACE_COMMAND_INDEX")
            need("line" in n and type(n["line"]) is int and n["line"] in TRACE_COMMANDS[commands[idx]],
                 "TRACE_LINE")
        elif "line" in n:
            literal(n["line"], 0, "TRACE_LINE")
    for i in range(len(nodes)):
        visited = set()
        j = i
        while "parent" in nodes[j]:
            need(j not in visited, "TRACE_CYCLE")
            visited.add(j)
            j = nodes[j]["parent"]
    return b


def trace_ref(o, graph, key="backtrace", required=False):
    if key not in o:
        need(not required, "TRACE_REQUIRED")
        return None
    return integer(o[key], high=len(graph["nodes"])-1, code="TRACE_REFERENCE")


def trace_origin(o, graph, command, line, key="backtrace"):
    ref = trace_ref(o, graph, key, required=True)
    n = graph["nodes"][ref]
    need("command" in n and graph["commands"][n["command"]] == command and n.get("line") == line,
         "TRACE_ORIGIN")


def relative_object(p, name, source):
    # Exact CMake4.5.2 default FULL path when source is outside the CMake
    # source directory and the sibling build tree: strip leading slash only.
    path = "CMakeFiles/" + name + ".dir/" + (p.source + "/" + source)[1:] + ".o"
    need(len(p.build + "/" + path) < 512, "OBJECT_GEOMETRY")
    return path


def dependencies(o, graph, key, core_id, want):
    rows = arr(o.get(key, []), cap=1, code="DEPENDENCY")
    need(len(rows) == int(want), "DEPENDENCY")
    if rows:
        row = obj(rows[0], ("id",), ("backtrace",), "DEPENDENCY")
        literal(row["id"], core_id, "DEPENDENCY")
        trace_ref(row, graph)


def compare_flags(got, expected, code):
    need(Counter(got) == Counter(expected), code)


def check_group(g, graph, p):
    obj(g, ("sourceIndexes", "language", "languageStandard", "compileCommandFragments", "includes"),
        (), "COMPILE_GROUP")
    exact_int_list(g["sourceIndexes"], (0,), "COMPILE_GROUP")
    literal(g["language"], "CXX", "COMPILE_LANGUAGE")
    ls = obj(g["languageStandard"], ("standard",), ("backtraces",), "COMPILE_STD")
    literal(ls["standard"], "20", "COMPILE_STD")
    if "backtraces" in ls:
        refs = arr(ls["backtraces"], cap=8, code="TRACE_REFERENCE")
        need(all(type(x) is int and 0 <= x < len(graph["nodes"]) for x in refs)
             and len(set(refs)) == len(refs), "TRACE_REFERENCE")
    frags = arr(g["compileCommandFragments"], cap=32, code="COMPILE_FLAGS")
    flat = []
    for item in frags:
        obj(item, ("fragment",), ("backtrace",), "COMPILE_FLAGS")
        trace_ref(item, graph)
        flat.extend(tokens(item["fragment"], empty=True, code="COMPILE_FLAGS"))
    compare_flags(flat, FLAGS, "COMPILE_FLAGS")
    inc = arr(g["includes"], 1, code="COMPILE_INCLUDE")[0]
    obj(inc, ("path",), ("backtrace",), "COMPILE_INCLUDE")
    literal(inc["path"], p.source + "/src", "COMPILE_INCLUDE")
    trace_ref(inc, graph)


def check_link(o, graph, p, name):
    if name == CORE:
        a = obj(o["archive"], (), ("commandFragments",), "ARCHIVE_PLAN")
        for row in arr(a.get("commandFragments", []), cap=4, code="ARCHIVE_PLAN"):
            obj(row, ("fragment", "role"), code="ARCHIVE_PLAN")
            literal(row["role"], "flags", "ARCHIVE_PLAN")
            need(not tokens(row["fragment"], empty=True, code="ARCHIVE_PLAN"), "ARCHIVE_PLAN")
        return
    l = obj(o["link"], ("language", "commandFragments"), (), "LINK_PLAN")
    literal(l["language"], "CXX", "LINK_PLAN")
    flags = []
    libraries = []
    for row in arr(l["commandFragments"], cap=16, code="LINK_PLAN"):
        obj(row, ("fragment", "role"), ("backtrace",), "LINK_PLAN")
        trace_ref(row, graph)
        ts = tokens(row["fragment"], empty=True, code="LINK_PLAN")
        if row["role"] == "flags":
            flags.extend(ts)
        elif row["role"] == "libraries":
            libraries.extend(ts)
        else:
            raise Hold("LINK_ROLE")
    compare_flags(flags, RELEASE, "LINK_FLAGS")
    need(len(libraries) == 1, "LINK_LIBRARY")
    role_path(libraries[0], p.build, p.build + "/libflitzfs_clean_core.a", "LINK_LIBRARY")


def check_target(o, p, role, target_id, core_id):
    name, typ, source, artifact, line = role
    required = ("codemodelVersion", "name", "id", "type", "paths", "nameOnDisk", "artifacts",
                "backtraceGraph", "backtrace", "sources", "compileGroups", "archive" if name == CORE else "link")
    optional = ("dependencies", "sourceGroups", "linkLibraries", "compileDependencies",
                "interfaceIncludes", "interfaceLinkLibraries", "interfaceCompileDependencies",
                "orderDependencies")
    obj(o, required, optional, "TARGET_SHAPE")
    check_version(o["codemodelVersion"], 2, 12, "TARGET_VERSION")
    literal(o["name"], name, "TARGET_ID")
    literal(o["id"], target_id, "TARGET_ID")
    literal(o["type"], typ, "TARGET_TYPE")
    need(o["paths"] == {"source": ".", "build": "."}, "TARGET_PATH")
    literal(o["nameOnDisk"], artifact, "ARTIFACT_PATH")
    a = arr(o["artifacts"], 1, code="ARTIFACT_PATH")[0]
    obj(a, ("path",), code="ARTIFACT_PATH")
    role_path(a["path"], p.build, p.build + "/" + artifact, "ARTIFACT_PATH")
    graph = check_trace(o["backtraceGraph"], p)
    trace_origin(o, graph, "add_library" if name == CORE else "add_executable", line)
    src = arr(o["sources"], 1, code="TARGET_SOURCE")[0]
    obj(src, ("path", "compileGroupIndex"), ("sourceGroupIndex", "backtrace", "backtraces"), "TARGET_SOURCE")
    literal(src["path"], p.source + "/" + source, "TARGET_SOURCE")
    literal(src["compileGroupIndex"], 0, "SOURCE_GROUP")
    trace_ref(src, graph)
    if "backtraces" in src:
        refs = arr(src["backtraces"], cap=4, code="TRACE_REFERENCE")
        need(all(type(x) is int and 0 <= x < len(graph["nodes"]) for x in refs)
             and len(set(refs)) == len(refs), "TRACE_REFERENCE")
    if "sourceGroups" in o:
        sg = arr(o["sourceGroups"], 1, code="SOURCE_GROUP")[0]
        obj(sg, ("name", "sourceIndexes"), code="SOURCE_GROUP")
        literal(sg["name"], "Source Files", "SOURCE_GROUP")
        exact_int_list(sg["sourceIndexes"], (0,), "SOURCE_GROUP")
        literal(src.get("sourceGroupIndex"), 0, "SOURCE_GROUP")
    else:
        need("sourceGroupIndex" not in src, "SOURCE_GROUP")
    group = arr(o["compileGroups"], 1, code="COMPILE_GROUP")[0]
    check_group(group, graph, p)
    want = name != CORE
    dependencies(o, graph, "dependencies", core_id, want)
    for key in ("linkLibraries", "compileDependencies", "orderDependencies"):
        if key in o:
            dependencies(o, graph, key, core_id, want if key != "orderDependencies" else False)
    for key in ("interfaceLinkLibraries", "interfaceCompileDependencies"):
        if key in o:
            arr(o[key], 0, code="INTERFACE_DEPENDENCY")
    if "interfaceIncludes" in o:
        incs = arr(o["interfaceIncludes"], int(name == CORE), code="INTERFACE_INCLUDE")
        if incs:
            inc = obj(incs[0], ("path",), ("backtrace", "languages"), "INTERFACE_INCLUDE")
            literal(inc["path"], p.source + "/src", "INTERFACE_INCLUDE")
            trace_ref(inc, graph)
            if "languages" in inc:
                need(inc["languages"] == ["CXX"], "INTERFACE_INCLUDE")
    check_link(o, graph, p, name)


def check_toolchains(o, p):
    role_version(o, "toolchains", 1, 1, ("toolchains",))
    chain = arr(o["toolchains"], 1, code="TOOLCHAIN")[0]
    obj(chain, ("language", "compiler", "sourceFileExtensions"), code="TOOLCHAIN")
    literal(chain["language"], "CXX", "TOOLCHAIN_LANGUAGE")
    need(chain["sourceFileExtensions"] == list(p.extensions), "TOOLCHAIN_EXTENSIONS")
    c = obj(chain["compiler"], ("path", "id", "version", "implicit"), (), "COMPILER")
    literal(c["path"], p.compiler, "COMPILER_PATH")
    literal(c["id"], "Clang", "COMPILER_ID")
    literal(c["version"], "23.1.8", "COMPILER_VERSION")
    im = obj(c["implicit"], ("includeDirectories", "linkDirectories", "linkLibraries"),
             ("linkFrameworkDirectories",), "COMPILER_IMPLICIT")
    need(im["includeDirectories"] == list(p.include_directories), "IMPLICIT_INCLUDES")
    need(im["linkDirectories"] == list(p.link_directories), "IMPLICIT_LINK_DIRS")
    need(im["linkLibraries"] == list(p.link_libraries), "IMPLICIT_LIBRARIES")
    if "linkFrameworkDirectories" in im:
        arr(im["linkFrameworkDirectories"], 0, code="IMPLICIT_FRAMEWORK")


def check_cmake_inputs(o, p):
    role_version(o, "cmakeFiles", 1, 1, ("paths", "inputs"))
    need(o["paths"] == {"source": p.project, "build": p.build}, "CMAKE_INPUT_ROOTS")
    stock = set(p.cmake_inputs)
    generated = {
        p.build + "/CMakeFiles/4.5.2/CMakeSystem.cmake",
        p.build + "/CMakeFiles/4.5.2/CMakeCXXCompiler.cmake",
    }
    source = p.project + "/CMakeLists.txt"
    seen = set()
    actual_stock = 0
    for row in arr(o["inputs"], cap=2048, code="CMAKE_INPUTS"):
        obj(row, ("path",), ("isGenerated", "isExternal", "isCMake"), "CMAKE_INPUT")
        for key in ("isGenerated", "isExternal", "isCMake"):
            if key in row:
                literal(row[key], True, "CMAKE_INPUT_FLAGS")
        path = row["path"]
        need(type(path) is str, "CMAKE_INPUT_PATH")
        if path.startswith("/"):
            abs_path(path, code="CMAKE_INPUT_PATH")
        else:
            need(path == "CMakeLists.txt", "CMAKE_INPUT_PATH")
            path = source
        need(path not in seen, "CMAKE_INPUT_DUPLICATE")
        seen.add(path)
        keys = set(row)
        if path == source:
            need(keys == {"path"} and row["path"] == "CMakeLists.txt", "CMAKE_INPUT_SOURCE")
        elif path in generated:
            need(keys == {"path", "isGenerated"}, "CMAKE_INPUT_GENERATED")
        elif path in stock:
            need(keys == {"path", "isExternal", "isCMake"}, "CMAKE_INPUT_STOCK")
            actual_stock += 1
        else:
            raise Hold("CMAKE_INPUT_EXTERNAL")
    need({source, *generated} <= seen and actual_stock > 0, "CMAKE_INPUT_CLOSURE")
    return len(seen), actual_stock

def configure_cache(p):
    """Fixed explicit configure settings; emitted source remains separate.

    The parent uses typed -D argv and exact tools, no shell or ambient cache.
    Values are also checked in the generated cache object.
    """
    s = dict(p.system_tools)
    return {
        "CMAKE_BUILD_TYPE": "Release",
        "CMAKE_CXX_COMPILER": p.compiler,
        "CMAKE_EXPORT_COMPILE_COMMANDS": "ON",
        "CMAKE_CXX_STANDARD": "20",
        "CMAKE_CXX_STANDARD_REQUIRED": "ON",
        "CMAKE_CXX_EXTENSIONS": "OFF",
        "CMAKE_CXX_SCAN_FOR_MODULES": "OFF",
        "CMAKE_CXX_FLAGS": "",
        "CMAKE_CXX_FLAGS_RELEASE": "-O3 -DNDEBUG",
        "CMAKE_INTERMEDIATE_DIR_STRATEGY": "FULL",
        "CMAKE_OBJECT_PATH_MAX": "1024",
        "CMAKE_FIND_USE_PACKAGE_REGISTRY": "OFF",
        "CMAKE_FIND_USE_SYSTEM_PACKAGE_REGISTRY": "OFF",
        "CMAKE_INSTALL_PREFIX": p.work + "/unused-install",
        **{"CMAKE_" + key: s[name] for key, name in
           (("MAKE_PROGRAM", "make"), ("LINKER", "ld"), ("AR", "ar"), ("RANLIB", "ranlib"),
            ("NM", "nm"), ("OBJDUMP", "objdump"), ("STRIP", "strip"),
            ("READELF", "readelf"), ("OBJCOPY", "objcopy"))},
    }


def cache_core(p):
    return {
        **configure_cache(p),
        "CMAKE_HOME_DIRECTORY": p.project,
        "CMAKE_CACHEFILE_DIR": p.build,
        "CMAKE_COMMAND": p.cmake,
        "CMAKE_CTEST_COMMAND": p.ctest,
        "CMAKE_ROOT": p.cmake_share,
        "CMAKE_GENERATOR": "Unix Makefiles",
        "CMAKE_PROJECT_NAME": PROJECT,
        PROJECT + "_SOURCE_DIR": p.project,
        PROJECT + "_BINARY_DIR": p.build,
        PROJECT + "_IS_TOP_LEVEL": "ON",
    }


def cache_optional(p):
    # Closed, known non-launcher CMake generated auxiliary roles and defaults.
    # An unobserved new key is a measured HOLD, not a generic waiver.
    values = {
        "CMAKE_CACHE_MAJOR_VERSION": ("4",),
        "CMAKE_CACHE_MINOR_VERSION": ("5",),
        "CMAKE_CACHE_PATCH_VERSION": ("2",),
        "CMAKE_COLOR_MAKEFILE": ("ON",),
        "CMAKE_CPACK_COMMAND": (p.cpack,),
        "CMAKE_CXX_FLAGS_DEBUG": ("-g",),
        "CMAKE_CXX_FLAGS_MINSIZEREL": ("-Os -DNDEBUG",),
        "CMAKE_CXX_FLAGS_RELWITHDEBINFO": ("-O2 -g -DNDEBUG",),
        "CMAKE_EXECUTABLE_FORMAT": ("ELF",),
        "CMAKE_FIND_PACKAGE_REDIRECTS_DIR": (p.build + "/CMakeFiles/pkgRedirects",),
        "CMAKE_GENERATOR_INSTANCE": ("",),
        "CMAKE_GENERATOR_PLATFORM": ("",),
        "CMAKE_GENERATOR_TOOLSET": ("",),
        "CMAKE_INSTALL_SO_NO_EXE": ("1",),
        "CMAKE_PLATFORM_INFO_INITIALIZED": ("1",),
        "CMAKE_PROJECT_DESCRIPTION": ("",),
        "CMAKE_PROJECT_HOMEPAGE_URL": ("",),
        "CMAKE_PROJECT_VERSION": ("",),
        "CMAKE_SKIP_INSTALL_RPATH": ("NO", "OFF"),
        "CMAKE_SKIP_RPATH": ("NO", "OFF"),
        "CMAKE_VERBOSE_MAKEFILE": ("FALSE", "OFF"),
        "CMAKE_CROSSCOMPILING": ("FALSE", "OFF"),
        "CMAKE_SYSTEM_NAME": ("Linux",),
        "CMAKE_CXX_COMPILER_WORKS": ("TRUE", "1"),
        "CMAKE_CXX_COMPILER_ABI": ("ELF",),
    }
    for role in ("EXE", "MODULE", "SHARED", "STATIC"):
        base = "CMAKE_" + role + "_LINKER_FLAGS"
        for suffix in ("", "_DEBUG", "_MINSIZEREL", "_RELEASE", "_RELWITHDEBINFO"):
            values[base + suffix] = ("",)
    for name, path in p.auxiliary_tools:
        values[name] = (path,)
    # Two explicitly absent optional foreign platform tool names may be reported
    # by CMake's own discovery, but are never invoked in this selected route.
    for name in ("CMAKE_DLLTOOL", "CMAKE_TAPI"):
        if name not in values:
            values[name] = (name + "-NOTFOUND",)
    return values


def check_cache(o, p):
    role_version(o, "cache", 2, 0, ("entries",))
    required = cache_core(p)
    optional = cache_optional(p)
    seen = set()
    for row in arr(o["entries"], cap=256, code="CACHE_ENTRIES"):
        obj(row, ("name", "type", "value"), ("properties",), "CACHE_ENTRY")
        name, typ, val = row["name"], row["type"], row["value"]
        need(type(name) is str and name not in seen and type(typ) is str and
             typ in ("BOOL", "FILEPATH", "PATH", "STRING", "INTERNAL", "STATIC", "UNINITIALIZED")
             and type(val) is str, "CACHE_ENTRY")
        seen.add(name)
        if name in required:
            literal(val, required[name], "CACHE_VALUE")
        elif name in optional:
            need(val in optional[name], "CACHE_VALUE")
        else:
            raise Hold("CACHE_KEY")
        props = set()
        for prop in arr(row.get("properties", []), cap=4, code="CACHE_PROPERTY"):
            obj(prop, ("name", "value"), code="CACHE_PROPERTY")
            n, v = prop["name"], prop["value"]
            need(type(n) is str and n in ("ADVANCED", "HELPSTRING", "STRINGS")
                 and n not in props and type(v) is str, "CACHE_PROPERTY")
            if n == "ADVANCED":
                need(v in ("0", "1"), "CACHE_PROPERTY")
            props.add(n)
    need((set(required) | {name for name, _ in p.auxiliary_tools}) <= seen, "CACHE_CLOSURE")
    return len(seen)


def check_index(index, p, replies, used):
    i = obj(index, ("cmake", "objects", "reply"), code="INDEX")
    cm = obj(i["cmake"], ("version", "paths", "generator"), code="INDEX_CMAKE")
    v = obj(cm["version"], ("major", "minor", "patch", "suffix", "string", "isDirty"), code="CMAKE_VERSION")
    for key, expected in (("major", 4), ("minor", 5), ("patch", 2), ("suffix", ""),
                          ("string", "4.5.2"), ("isDirty", False)):
        literal(v[key], expected, "CMAKE_VERSION")
    need(cm["paths"] == {"cmake": p.cmake, "ctest": p.ctest, "cpack": p.cpack, "root": p.cmake_share},
         "INDEX_TOOL_PATHS")
    gen = obj(cm["generator"], ("name", "multiConfig"), code="GENERATOR")
    literal(gen["name"], "Unix Makefiles", "GENERATOR")
    literal(gen["multiConfig"], False, "GENERATOR")
    expect = {kind + "-v" + str(major): (kind, major, minor) for kind, major, minor in QUERIES}
    reply = obj(i["reply"], tuple(expect), code="QUERY_ROSTER")
    summaries = {}
    files = {}

    def reference(row, kind, major, minor):
        obj(row, ("kind", "version", "jsonFile"), code="INDEX_REFERENCE")
        literal(row["kind"], kind, "INDEX_REFERENCE")
        check_version(row["version"], major, minor, "INDEX_REFERENCE")
        return leaf(row["jsonFile"])

    for query, (kind, major, minor) in expect.items():
        name = reference(reply[query], kind, major, minor)
        need(name in replies and name not in used, "REPLY_ROSTER")
        used.add(name)
        value = json_body(replies[name])
        need(type(value) is dict and value.get("kind") == kind, "INDEX_REFERENCE")
        check_version(value.get("version"), major, minor, "INDEX_REFERENCE")
        summaries[kind] = value
        files[kind] = name
    seen = set()
    for row in arr(i["objects"], 4, code="INDEX_OBJECTS"):
        obj(row, ("kind", "version", "jsonFile"), code="INDEX_OBJECTS")
        kind = row["kind"]
        need(type(kind) is str and kind in files and kind not in seen, "INDEX_OBJECTS")
        major, minor = next((ma, mi) for k, ma, mi in QUERIES if k == kind)
        name = reference(row, kind, major, minor)
        need(name == files[kind], "INDEX_REFERENCE")
        seen.add(kind)
    return summaries


def check_codemodel(o, p, replies, used):
    role_version(o, "codemodel", 2, 12, ("paths", "configurations"))
    need(o["paths"] == {"source": p.project, "build": p.build}, "CODEMODEL_ROOTS")
    c = arr(o["configurations"], 1, code="CONFIGURATION")[0]
    obj(c, ("name", "directories", "projects", "targets"), ("abstractTargets",), "CONFIGURATION")
    literal(c["name"], "Release", "CONFIGURATION")
    if "abstractTargets" in c:
        arr(c["abstractTargets"], 0, code="ABSTRACT_TARGET")
    d = arr(c["directories"], 1, code="DIRECTORY")[0]
    obj(d, ("source", "build", "projectIndex", "targetIndexes", "minimumCMakeVersion", "jsonFile"),
        ("abstractTargetIndexes",), "DIRECTORY")
    literal(d["source"], ".", "DIRECTORY")
    literal(d["build"], ".", "DIRECTORY")
    literal(d["projectIndex"], 0, "DIRECTORY")
    exact_int_list(d["targetIndexes"], (0, 1, 2), "DIRECTORY")
    need(d["minimumCMakeVersion"] == {"string": "3.22"}, "DIRECTORY_VERSION")
    if "abstractTargetIndexes" in d:
        arr(d["abstractTargetIndexes"], 0, code="ABSTRACT_TARGET")
    pr = arr(c["projects"], 1, code="PROJECT")[0]
    obj(pr, ("name", "directoryIndexes", "targetIndexes"), ("abstractTargetIndexes",), "PROJECT")
    literal(pr["name"], PROJECT, "PROJECT")
    exact_int_list(pr["directoryIndexes"], (0,), "PROJECT")
    exact_int_list(pr["targetIndexes"], (0, 1, 2), "PROJECT")
    if "abstractTargetIndexes" in pr:
        arr(pr["abstractTargetIndexes"], 0, code="ABSTRACT_TARGET")
    name = leaf(d["jsonFile"])
    need(name in replies and name not in used, "REPLY_ROSTER")
    used.add(name)
    directory = json_body(replies[name])
    obj(directory, ("codemodelVersion", "paths", "installers", "backtraceGraph"), code="DIRECTORY_OBJECT")
    check_version(directory["codemodelVersion"], 2, 12, "DIRECTORY_VERSION")
    need(directory["paths"] == {"source": ".", "build": "."}, "DIRECTORY_OBJECT")
    arr(directory["installers"], 0, code="INSTALLER")
    check_trace(directory["backtraceGraph"], p)
    by_name = {}
    ids = set()
    for target in arr(c["targets"], 3, code="TARGET_ROSTER"):
        obj(target, ("name", "id", "directoryIndex", "projectIndex", "jsonFile"), code="TARGET_REFERENCE")
        n, identity = target["name"], target["id"]
        need(type(n) is str and n in (CORE, CONTRACT, DEV) and n not in by_name
             and type(identity) is str and IDENT.fullmatch(identity) is not None
             and identity not in ids, "TARGET_REFERENCE")
        literal(target["directoryIndex"], 0, "TARGET_REFERENCE")
        literal(target["projectIndex"], 0, "TARGET_REFERENCE")
        file = leaf(target["jsonFile"])
        need(file in replies and file not in used, "REPLY_ROSTER")
        used.add(file)
        ids.add(identity)
        by_name[n] = (identity, json_body(replies[file]))
    need(set(by_name) == {CORE, CONTRACT, DEV}, "TARGET_ROSTER")
    for role in TARGETS:
        identity, body = by_name[role[0]]
        check_target(body, p, role, identity, by_name[CORE][0])
    need(used == set(replies), "REPLY_ROSTER")


def compile_db(raw, p):
    rows = arr(json_body(raw), 3, code="COMPILE_DB")
    by_file = {p.source + "/" + row[2]: row for row in TARGETS}
    seen = set()
    for row in rows:
        obj(row, ("directory", "command", "file", "output"), code="COMPILE_DB_ROW")
        literal(row["directory"], p.build, "COMPILE_DB_DIRECTORY")
        file = row["file"]
        need(type(file) is str and file in by_file and file not in seen, "COMPILE_DB_SOURCE")
        seen.add(file)
        name, _, source, _, _ = by_file[file]
        relative = relative_object(p, name, source)
        expected = p.build + "/" + relative
        role_path(row["output"], p.build, expected, "COMPILE_DB_OUTPUT")
        args = tokens(row["command"], code="COMPILE_DB_ARGV")
        need(len(args) >= 5 and args[0] == p.compiler and args.count("-o") == 1
             and args.count("-c") == 1, "COMPILE_DB_ARGV")
        out = args.index("-o")
        inp = args.index("-c")
        need(0 < out < len(args)-1 and 0 < inp < len(args)-1 and
             len({0, out, out+1, inp, inp+1}) == 5, "COMPILE_DB_ARGV")
        role_path(args[out+1], p.build, expected, "COMPILE_DB_OUTPUT")
        literal(args[inp+1], file, "COMPILE_DB_SOURCE")
        flags = tuple(x for i, x in enumerate(args) if i not in (0, out, out+1, inp, inp+1))
        compare_flags(flags, ("-I" + p.source + "/src", *FLAGS), "COMPILE_DB_FLAGS")
    need(seen == set(by_file), "COMPILE_DB_CLOSURE")


def ascii_lines(raw, cap, code):
    need(type(raw) is bytes and 0 < len(raw) <= cap, code)
    try:
        text = raw.decode("ascii", "strict")
    except UnicodeError:
        raise Hold(code) from None
    need(text.endswith("\n") and "\r" not in text and "\0" not in text
         and all(c == "\n" or c == "\t" or 32 <= ord(c) <= 126 for c in text), code)
    return text[:-1].split("\n")


def check_link_scripts(scripts, p):
    need(type(scripts) is dict and set(scripts) == {CORE, CONTRACT, DEV}, "LINK_SCRIPT_ROSTER")
    system = dict(p.system_tools)
    for name, _, source, artifact, _ in TARGETS:
        lines = ascii_lines(scripts[name], 8192, "LINK_SCRIPT")
        role = p.build + "/" + relative_object(p, name, source)
        expected = p.build + "/" + artifact
        if name == CORE:
            need(len(lines) == 2, "ARCHIVE_SCRIPT")
            a, b = tuple(tokens(x, code="ARCHIVE_SCRIPT") for x in lines)
            need(len(a) == 4 and len(b) == 2 and a[:2] == (system["ar"], "qc")
                 and b[0] == system["ranlib"], "ARCHIVE_SCRIPT")
            role_path(a[2], p.build, expected, "ARCHIVE_SCRIPT")
            role_path(a[3], p.build, role, "ARCHIVE_SCRIPT")
            role_path(b[1], p.build, expected, "ARCHIVE_SCRIPT")
        else:
            need(len(lines) == 1, "LINK_SCRIPT")
            a = tokens(lines[0], code="LINK_SCRIPT")
            need(len(a) == 7 and a[0] == p.compiler and a[1:3] == RELEASE and a[4] == "-o",
                 "LINK_SCRIPT")
            role_path(a[3], p.build, role, "LINK_SCRIPT")
            role_path(a[5], p.build, expected, "LINK_SCRIPT")
            role_path(a[6], p.build, p.build + "/libflitzfs_clean_core.a", "LINK_SCRIPT")


def check_static_testfile(raw, p):
    # Exact nonrecursive literal grammar. No CMake language interpreter and no
    # comment continuation, bracket strings, variable expansions or includes.
    lines = ascii_lines(raw, 8192, "TESTFILE")
    need(len(lines) == 8 and lines[0].startswith("# CMake generated Testfile for")
         and lines[1] == "# Source directory: " + p.project
         and lines[2] == "# Build directory: " + p.build
         and all(re.fullmatch(r"# [A-Za-z0-9 ,.'()-]{0,180}", x) for x in lines[:1] + lines[3:6]),
         "TESTFILE_HEADER")
    expected = 'add_test("clean_core_contract" "' + p.contract + '")'
    literal(lines[6], expected, "TESTFILE_COMMAND")
    prefix = 'set_tests_properties("clean_core_contract" PROPERTIES'
    row = lines[7]
    need(row.startswith(prefix) and row.endswith(")"), "TESTFILE_PROPERTIES")
    rest = row[len(prefix):-1]
    props = {}
    pattern = re.compile(r' +([A-Z_]+) "([^"\n\r\\$]*)"')
    pos = 0
    while pos < len(rest):
        hit = pattern.match(rest, pos)
        need(hit is not None, "TESTFILE_PROPERTIES")
        k, v = hit.groups()
        need(k not in props and len(props) < 5, "TESTFILE_PROPERTIES")
        props[k] = v
        pos = hit.end()
    cm = p.project + "/CMakeLists.txt"
    need(props == {"LABELS": "clean-product-development", "RUN_SERIAL": "TRUE", "TIMEOUT": "120",
                   "_CMAKE_TEST_BUILD_DEPENDS": p.contract,
                   "_BACKTRACE_TRIPLES": cm + ";32;add_test;" + cm + ";0;"},
         "TESTFILE_PROPERTIES")


@dataclass(frozen=True)
class PrebuildShape:
    profile_sha256: str
    document_sha256: str
    reply_files: int
    cmake_inputs: int
    stock_inputs: int
    cache_entries: int
    targets: int = 3
    translations: int = 3
    test_definitions: int = 1
    # This value is not an execution admission or lifetime receipt.


def digest_roles(bodies):
    h = sha256()
    for name in sorted(bodies):
        raw = bodies[name]
        need(type(name) is str and type(raw) is bytes, "BODY_PIN")
        name_bytes = name.encode("ascii")
        h.update(len(name_bytes).to_bytes(4, "little"))
        h.update(name_bytes)
        h.update(len(raw).to_bytes(8, "little"))
        h.update(sha256(raw).digest())
    return h.hexdigest()


def prebuild_shape(p, replies, db, testfile, scripts):
    profile_check(p)
    need(type(replies) is dict and len(replies) == 9, "REPLY_ROSTER")
    for name, raw in replies.items():
        leaf(name)
        need(type(raw) is bytes and 0 < len(raw) <= MAX_JSON, "REPLY_EXTENT")
    need(sum(len(raw) for raw in replies.values()) <= MAX_REPLY_TOTAL, "REPLY_TOTAL")
    indexes = [x for x in replies if x.startswith("index-")]
    need(len(indexes) == 1 and not any(x.startswith("error-") for x in replies), "INDEX_ROSTER")
    index = indexes[0]
    used = {index}
    roles = check_index(json_body(replies[index]), p, replies, used)
    check_codemodel(roles["codemodel"], p, replies, used)
    check_toolchains(roles["toolchains"], p)
    input_count, stock_count = check_cmake_inputs(roles["cmakeFiles"], p)
    cache_count = check_cache(roles["cache"], p)
    compile_db(db, p)
    check_static_testfile(testfile, p)
    check_link_scripts(scripts, p)
    all_bodies = {"reply/" + key: value for key, value in replies.items()}
    all_bodies["compile_commands.json"] = db
    all_bodies["CTestTestfile.cmake"] = testfile
    all_bodies.update({"link/" + key: value for key, value in scripts.items()})
    return PrebuildShape(profile_pin(p), digest_roles(all_bodies), len(replies), input_count, stock_count, cache_count)


def check_listing(raw, p):
    o = obj(json_body(raw), ("kind", "version", "backtraceGraph", "tests"), code="LISTING")
    literal(o["kind"], "ctestInfo", "LISTING")
    check_version(o["version"], 1, 0, "LISTING_VERSION")
    graph = check_trace(o["backtraceGraph"], p)
    row = arr(o["tests"], 1, code="LISTING_ROSTER")[0]
    obj(row, ("name", "config", "backtrace", "command", "properties"), code="LISTING_TEST")
    literal(row["name"], "clean_core_contract", "LISTING_TEST")
    literal(row["config"], "Release", "LISTING_CONFIG")
    need(row["command"] == [p.contract], "LISTING_COMMAND")
    trace_origin(row, graph, "add_test", 32)
    props = {}
    for prop in arr(row["properties"], 4, code="LISTING_PROPERTIES"):
        obj(prop, ("name", "value"), code="LISTING_PROPERTY")
        key = prop["name"]
        need(type(key) is str and key not in props, "LISTING_PROPERTY")
        props[key] = prop["value"]
    need(set(props) == {"LABELS", "RUN_SERIAL", "TIMEOUT", "WORKING_DIRECTORY"}, "LISTING_PROPERTIES")
    need(props["LABELS"] == ["clean-product-development"], "LISTING_LABEL")
    literal(props["RUN_SERIAL"], True, "LISTING_SERIAL")
    need(type(props["TIMEOUT"]) in (int, Decimal) and props["TIMEOUT"] == 120, "LISTING_TIMEOUT")
    literal(props["WORKING_DIRECTORY"], p.build, "LISTING_DIRECTORY")


def expected_artifacts(p):
    return tuple(path for name, _, src, artifact, _ in TARGETS for path in
                 (p.build + "/" + relative_object(p, name, src), p.build + "/" + artifact))


@dataclass(frozen=True)
class ArtifactObservation:
    # Parent must independently verify a same-held regular single-link file,
    # exact bytes and names and known closes. This inert type is not authority.
    path: str
    size: int
    sha256: str
    dev: int
    ino: int
    uid: int
    mode: int
    nlink: int
    ctime_ns: int
    mtime_ns: int


def check_artifacts(p, records, owner):
    integer(owner, high=2**32-1, code="ARTIFACT_OWNER")
    need(type(records) is tuple and len(records) == 6, "ARTIFACT_ROSTER")
    expected = expected_artifacts(p)
    seen = set()
    for o, path in zip(records, expected, strict=True):
        need(type(o) is ArtifactObservation, "ARTIFACT_RECORD")
        literal(o.path, path, "ARTIFACT_PATH")
        integer(o.size, 1, MAX_ARTIFACT, "ARTIFACT_EXTENT")
        need(type(o.sha256) is str and SHA.fullmatch(o.sha256) is not None
             and o.sha256 != "0"*64, "ARTIFACT_PIN")
        integer(o.dev, 0, 2**64-1, "ARTIFACT_ID")
        integer(o.ino, 1, 2**64-1, "ARTIFACT_ID")
        need((o.dev, o.ino) not in seen, "ARTIFACT_ID")
        seen.add((o.dev, o.ino))
        literal(o.uid, owner, "ARTIFACT_OWNER")
        integer(o.mode, 0, 0o177777, "ARTIFACT_MODE")
        need(o.mode & 0o170000 == 0o100000 and not o.mode & 0o7022, "ARTIFACT_MODE")
        if path in (p.contract, p.build + "/" + DEV):
            need(o.mode & 0o100, "ARTIFACT_EXECUTABLE")
        literal(o.nlink, 1, "ARTIFACT_LINKS")
        integer(o.ctime_ns, 1, 2**63-1, "ARTIFACT_TIME")
        integer(o.mtime_ns, 1, 2**63-1, "ARTIFACT_TIME")
    return records


def depfile(raw, p, role):
    name, _, source, _, _ = role
    lines = ascii_lines(raw, MAX_JSON, "DEPENDENCY_FILE")
    # Only the compiler's ordinary escaped physical line joining; no Make
    # evaluation, variables, include, order-only, phony or escaped-path tricks.
    joined = "\n".join(lines)
    joined = joined.replace("\\\n", " ")
    need("\\" not in joined and "\n" not in joined and joined.count(":") == 1,
         "DEPENDENCY_FILE")
    left, right = joined.split(":", 1)
    target = tokens(left, code="DEPENDENCY_FILE")
    need(len(target) == 1, "DEPENDENCY_TARGET")
    relative = relative_object(p, name, source)
    role_path(target[0], p.build, p.build + "/" + relative, "DEPENDENCY_TARGET")
    # Compile depfiles may exceed the shell command's 128-token cap. Paths use
    # one narrow literal token each with no quote or shell processing.
    names = right.split()
    need(0 < len(names) <= 4096 and len(set(names)) == len(names), "DEPENDENCY_NAMES")
    expected = {p.source + "/" + x for x in (source, *HEADERS)}
    stock = set(p.stock_headers)
    seen = set()
    nstock = 0
    for path in names:
        abs_path(path, code="DEPENDENCY_PATH")
        if path in expected:
            seen.add(path)
        elif path in stock:
            nstock += 1
        else:
            raise Hold("DEPENDENCY_PATH")
    need(seen == expected and nstock > 0, "DEPENDENCY_CLOSURE")
    return nstock


@dataclass(frozen=True)
class PostbuildShape:
    prebuild: PrebuildShape
    artifacts: tuple[ArtifactObservation, ...]
    listing_sha256: str
    stock_dependency_counts: tuple[int, ...]
    archive_members: int = 1
    listed_tests: int = 1


def postbuild_shape(p, before, replies, db, testfile, scripts, records, owner,
                    depfiles, archive_roster, archive_member, listing):
    # Caller separately proves configure/build natural direct and all descendant
    # retirement, complete captures, repeated source/stock and actual held files.
    need(type(before) is PrebuildShape, "PHASE_PREBUILD")
    need(prebuild_shape(p, replies, db, testfile, scripts) == before, "PHASE_REGENERATION")
    check_artifacts(p, records, owner)
    need(type(depfiles) is dict and set(depfiles) == {CORE, CONTRACT, DEV}, "DEPENDENCY_ROSTER")
    counts = tuple(depfile(depfiles[role[0]], p, role) for role in TARGETS)
    need(type(archive_roster) is bytes and archive_roster == b"clean_file_core.cpp.o\n", "ARCHIVE_ROSTER")
    core_object = records[0]
    need(type(archive_member) is bytes and len(archive_member) == core_object.size
         and len(archive_member) <= MAX_ARTIFACT and sha256(archive_member).hexdigest() == core_object.sha256,
         "ARCHIVE_MEMBER")
    check_listing(listing, p)
    return PostbuildShape(before, records, sha256(listing).hexdigest(), counts)


def verbose_marker(raw, p):
    lines = ascii_lines(raw, MAX_OUTPUT, "CTEST_OUTPUT")
    need(len(lines) <= 4096, "CTEST_OUTPUT")
    markers = [line for line in lines if "FLITZFS_CLEAN_CORE_LINK_" in line]
    need(markers == ["1: " + MARKER], "CTEST_MARKER")
    result = [line for line in lines if re.search(r"\bTest #[0-9]+:", line)]
    need(len(result) == 1 and re.fullmatch(
        r"1/1 Test #1: clean_core_contract[ .]+Passed[ ]+[0-9]{1,3}[.][0-9]{2} sec", result[0]) is not None,
        "CTEST_RESULT")
    summary = [line for line in lines if "tests passed," in line or "tests failed out of" in line]
    need(summary == ["100% tests passed, 0 tests failed out of 1"], "CTEST_SUMMARY")
    cwd = [line for line in lines if "Working Directory:" in line]
    need(cwd == ["1: Working Directory: " + p.build], "CTEST_DIRECTORY")


@dataclass(frozen=True)
class TestReadyShape:
    postbuild: PostbuildShape


def test_ready_shape(p, after_build, replies, db, testfile, scripts, records, owner, listing):
    # No CTest listing is permitted before build in the external actor. Here
    # compare the already captured postbuild list and generated/body repeats
    # immediately before the single actual CTest launch; no executable call.
    need(type(after_build) is PostbuildShape, "PHASE_POSTBUILD")
    need(prebuild_shape(p, replies, db, testfile, scripts) == after_build.prebuild,
         "PHASE_REGENERATION")
    need(check_artifacts(p, records, owner) == after_build.artifacts, "ARTIFACT_REPEAT")
    check_listing(listing, p)
    need(sha256(listing).hexdigest() == after_build.listing_sha256, "LISTING_REPEAT")
    return TestReadyShape(after_build)


def test_result_shape(p, ready, repeated_records, owner, stdout, stderr, rc):
    # External parent owns direct+descendant termination and all capture owners.
    # This purely checks the bounded text and exact repeated held-value roster.
    profile_check(p)
    need(type(ready) is TestReadyShape and type(ready.postbuild) is PostbuildShape
         and type(ready.postbuild.prebuild) is PrebuildShape
         and ready.postbuild.prebuild.profile_sha256 == profile_pin(p), "PHASE_TEST_READY")
    literal(rc, 0, "CTEST_EXIT")
    need(type(stderr) is bytes and stderr == b"", "CTEST_STDERR")
    need(check_artifacts(p, repeated_records, owner) == ready.postbuild.artifacts, "ARTIFACT_REPEAT")
    verbose_marker(stdout, p)
    return {"configured_targets": 3, "compiled_roles": 3, "listed_tests": 1,
            "marker_shape": 1, "contained_actual": "UNASSESSED", "native": "NO",
            "store": "NO", "product": "NO"}
