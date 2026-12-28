"""Exact public singleton FS Clang pilot admission; no scanner or material-coverage claim."""
import ast
import hashlib
import inspect
import json
import os
from pathlib import Path
import re
import resource
import time
import types
import stat
import subprocess
import sys
import tempfile
import unittest

REPO="strmt7/FlitzFS"
BRANCH="refs/heads/main"
APPROVED_BEFORE="19f543962c2b7acb6c08a9cc9161d509294966ee"
APPROVED_BEFORE_TREE="c6d58f4128fd1d13dabfc28a6886a510d6e38cdc"
APPROVED_PATHS=(
    ".github/workflows/clang-fs-l0-configuration.yml",
    ".github/workflows/clang-known-calibration.yml",
    "LICENSING.md",
    "tools/ci/clang_fs_l0_analyzer.py",
    "tools/ci/clang_fs_l0_configure.py",
    "tools/ci/clang_fs_l0_policy.json",
    "tools/ci/clang_fs_l0_profile.py",
    "tools/ci/clang_known_calibration.py",
    "tools/ci/clang_public_push_gate.py",
    "tools/ci/test_clang_fs_l0_analyzer.py",
    "tools/ci/test_clang_fs_l0_profile.py",
    "tools/ci/test_clang_known_calibration.py",
    "tools/ci/test_clang_public_push_gate.py",
)
CAP=4*1024**2
REASONS=("environment","event-path","event-extent","event-json","event-context","event-before-head",
         "event-flags","event-singleton","source-root","git-tool","git-launch","git-timeout",
         "git-retirement","git-stream","git-result","git-head","commit-identity","commit-header",
         "commit-parent","commit-before-tree","changed-roster","changed-format","changed-exact",
         "event-post","git-post","route-policy","route-native","route-nonregular",
         "route-material","route-shape","route-transition","route-output","unexpected")

class PushHold(ValueError):
    def __init__(self,reason):
        self.reason=reason if reason in REASONS else "unexpected"
        super().__init__(self.reason)

def need(ok,reason):
    if not ok:
        raise PushHold(reason)

def vid(value):
    return type(value) is str and re.fullmatch(r"[0-9a-f]{40}",value) is not None

def strict_event(body):
    need(type(body) is bytes and 0<len(body)<=CAP,"event-extent")
    def pairs(rows):
        out={}
        for k,v in rows:
            need(k not in out,"event-json")
            out[k]=v
        return out
    def invalid(_):
        raise PushHold("event-json")
    try:
        value=json.loads(body.decode("utf-8","strict"),object_pairs_hook=pairs,parse_constant=invalid)
    except PushHold:
        raise
    except (UnicodeError,ValueError,RecursionError):
        raise PushHold("event-json") from None
    need(type(value) is dict,"event-json")
    return value

def event_claim(value,head,before):
    need(type(value) is dict,"event-context")
    repo=value.get("repository")
    need(type(repo) is dict and repo.get("full_name")==REPO and repo.get("private") is False
         and repo.get("visibility")=="public" and value.get("ref")==BRANCH,"event-context")
    need(vid(head) and vid(before) and head!=before and head!="0"*40 and before!="0"*40
         and value.get("before")==before and value.get("after")==head,"event-before-head")
    need(all(value.get(k) is False for k in ("created","deleted","forced")),"event-flags")
    commits=value.get("commits")
    last=value.get("head_commit")
    need(type(commits) is list and len(commits)==1 and type(commits[0]) is dict
         and commits[0].get("id")==head and commits[0].get("distinct") is True
         and type(last) is dict and last.get("id")==head and last.get("distinct") is True,"event-singleton")
    return {"head":head,"before":before,"commits":1}

def native_commit(body):
    need(type(body) is bytes and 0<len(body)<=CAP,"commit-identity")
    return hashlib.sha1(b"commit "+str(len(body)).encode("ascii")+b"\0"+body,usedforsecurity=False).hexdigest()

def commit_header(body):
    head,sep,_=body.partition(b"\n\n")
    rows=head.split(b"\n")
    need(sep==b"\n\n" and len(rows)>=2 and re.fullmatch(rb"tree [0-9a-f]{40}",rows[0]),"commit-header")
    parents=[]
    for row in rows[1:]:
        if not row.startswith(b"parent "):
            break
        need(re.fullmatch(rb"parent [0-9a-f]{40}",row),"commit-header")
        parents.append(row[7:].decode("ascii"))
    need([row for row in rows[1:] if row.startswith(b"parent ")]==
         [b"parent "+v.encode("ascii") for v in parents],"commit-header")
    return rows[0][5:].decode("ascii"),parents

def path_roster(paths):
    need(type(paths) in (tuple,list) and 1<=len(paths)<=64 and all(
         type(p) is str and 0<len(p)<=256 and p.isascii() and all(
             segment not in ("",".","..") and re.fullmatch(r"[A-Za-z0-9_.-]+",segment)
             for segment in p.split("/")) for p in paths),"changed-roster")
    need(tuple(paths)==tuple(sorted(set(paths))),"changed-roster")
    return {p.encode("ascii") for p in paths}

def commit_join(current,previous,head,before,before_tree,changed,expected_paths):
    need(vid(head) and vid(before) and head!=before and native_commit(current)==head
         and native_commit(previous)==before,"commit-identity")
    tree,parents=commit_header(current)
    old_tree,_=commit_header(previous)
    need(parents==[before],"commit-parent")
    need(vid(before_tree) and old_tree==before_tree,"commit-before-tree")
    expected=path_roster(expected_paths)
    need(type(changed) is bytes and 0<len(changed)<=16384 and changed.endswith(b"\0"),"changed-format")
    names=changed[:-1].split(b"\0")
    need(len(names)==len(set(names)) and all(names),"changed-format")
    need(set(names)==expected,"changed-exact")
    return {"head":head,"before":before,"tree":tree,"before_tree":old_tree,"changed":len(names)}

def approved_push_marker(receipt):
    """Strict presentation of the actual exact independently admitted roster."""
    need(type(receipt) is dict and type(receipt.get("result")) is dict,
         "changed-exact")
    result=receipt["result"]
    need(type(result.get("changed")) is int and result["changed"]==len(APPROVED_PATHS),
         "changed-exact")
    return ("CLANG_PUBLIC_PUSH_GATE state=OBSERVED_SINGLETON changed="
            +str(result["changed"])+" selection=pilot scanner=NO")

def current_commit_join(current,previous,head,before,changed):
    """Derive the complete native changed roster for a later ordinary push.

    GitHub Actions' push event omits changed-file arrays. Actual Git reads
    both commits and the complete unrenamed changed-name stream. Source
    material and actor identities are independently checked downstream.
    """
    need(vid(head) and vid(before) and head!=before and native_commit(current)==head
         and native_commit(previous)==before,"commit-identity")
    tree,parents=commit_header(current)
    old_tree,_=commit_header(previous)
    need(parents==[before],"commit-parent")
    need(type(changed) is bytes and 0<len(changed)<=16384 and changed.endswith(b"\0"),
         "changed-format")
    names=changed[:-1].split(b"\0")
    need(len(names)==len(set(names)) and all(names),"changed-format")
    try:
        roster=tuple(sorted(name.decode("ascii","strict") for name in names))
    except UnicodeError:
        raise PushHold("changed-roster") from None
    need(path_roster(roster)==set(names),"changed-roster")
    triggers=tuple(p for p in roster if p in APPROVED_PATHS)
    need(bool(triggers),"changed-exact")
    return {"head":head,"before":before,"tree":tree,"before_tree":old_tree,
            "changed":len(names),"roster":list(roster),"triggers":list(triggers),
            "subject":"CURRENT_SINGLETON_MATERIAL_GATE_REQUIRED"}

def current_push_marker(receipt):
    need(type(receipt) is dict and type(receipt.get("result")) is dict,"changed-exact")
    result=receipt["result"]
    if result.get("subject") is None:
        return approved_push_marker(receipt)
    need(result.get("subject")=="CURRENT_SINGLETON_MATERIAL_GATE_REQUIRED"
         and type(result.get("changed")) is int and type(result.get("roster")) in (tuple,list)
         and result["changed"]==len(result["roster"]) and type(result.get("triggers")) in (tuple,list),
         "changed-exact")
    roster=tuple(result["roster"])
    path_roster(roster)
    triggers=tuple(p for p in roster if p in APPROVED_PATHS)
    need(triggers and triggers==tuple(result["triggers"]),"changed-exact")
    return ("CLANG_PUBLIC_PUSH_GATE state=OBSERVED_CURRENT_SINGLETON changed="
            +str(result["changed"])+" selection=pilot material=PENDING scanner=NO")

def stamp(s):
    return s.st_dev,s.st_ino,s.st_size,s.st_mode,s.st_uid,s.st_nlink,s.st_mtime_ns,s.st_ctime_ns

def read_exact(path,limit,*,single_link=True):
    a=path.lstat()
    need(path.resolve(strict=True)==path and stat.S_ISREG(a.st_mode) and not path.is_symlink()
         and (not single_link or a.st_nlink==1) and 0<=a.st_size<=limit,"git-stream")
    with path.open("rb") as f:
        data=f.read(a.st_size+1)
        z=os.fstat(f.fileno())
    c=path.lstat()
    need(stamp(a)==stamp(z)==stamp(c) and len(data)==a.st_size,"git-stream")
    return data

def tool(git):
    a=git.lstat()
    need(git.resolve(strict=True)==git and stat.S_ISREG(a.st_mode)
         and a.st_uid==0 and not a.st_mode&0o022 and not os.access(git,os.W_OK)
         and bool(a.st_mode&0o111),"git-tool")
    return hashlib.sha256(read_exact(git,32*1024**2,single_link=False)).hexdigest()

def limits():
    resource.setrlimit(resource.RLIMIT_CORE,(0,0))
    resource.setrlimit(resource.RLIMIT_FSIZE,(CAP,CAP))
    resource.setrlimit(resource.RLIMIT_CPU,(30,30))

DIRECT_OWNER_PIN=(4186,"ff987c3019b1f5d5d15e553754bfe34636dbb4273f0629c582ba9acad3c649ff","e82cef05711a28ea51be0502a1da26a99ae94987")
_DIRECT_OWNER=None

def direct_owner():
    global _DIRECT_OWNER
    if _DIRECT_OWNER is None:
        path=Path(__file__).resolve(strict=True).parent/"flitz_unreaped_direct_child.py"
        raw=read_exact(path,DIRECT_OWNER_PIN[0])
        native=hashlib.sha1(b"blob "+str(len(raw)).encode("ascii")+b"\0"+raw,
                            usedforsecurity=False).hexdigest()
        need((len(raw),hashlib.sha256(raw).hexdigest(),native)==DIRECT_OWNER_PIN,"git-tool")
        module=types.ModuleType("exact_fs_push_direct_owner")
        module.__file__=str(path)
        sys.modules[module.__name__]=module
        exec(compile(raw,str(path),"exec",dont_inherit=True,optimize=0),module.__dict__)
        _DIRECT_OWNER=module
    return _DIRECT_OWNER

def git_command(git,args,workspace,home,work,label):
    argv=[str(git),"-c","core.hooksPath=/dev/null","-c","protocol.allow=never","--no-replace-objects","--no-optional-locks",*args]
    env={"PATH":"/usr/bin:/bin","HOME":str(home),"TMPDIR":str(work),"LC_ALL":"C","LANG":"C",
         "GIT_CONFIG_NOSYSTEM":"1","GIT_CONFIG_GLOBAL":"/dev/null","GIT_NO_REPLACE_OBJECTS":"1",
         "GIT_OPTIONAL_LOCKS":"0","GIT_NO_LAZY_FETCH":"1","GIT_TERMINAL_PROMPT":"0"}
    op=work/(label+".stdout")
    ep=work/(label+".stderr")
    owner=direct_owner()
    try:
        with op.open("xb") as so,ep.open("xb") as se:
            owner.before_launch()
            until=time.monotonic()+45.0
            p=subprocess.Popen(argv,cwd=workspace,env=env,stdin=subprocess.DEVNULL,stdout=so,stderr=se,
                               close_fds=True,start_new_session=True,preexec_fn=limits)
            try:
                rc,evidence=owner.wait_natural(p,until)
            except (owner.DirectHold,OSError,subprocess.SubprocessError):
                raise PushHold("git-retirement") from None
    except owner.DirectHold:
        raise PushHold("git-retirement") from None
    except (OSError,subprocess.SubprocessError):
        raise PushHold("git-launch") from None
    need(evidence=={"pidfdObservation":True,"knownDirectClose":True,"descendants":"UNASSESSED"},"git-retirement")
    try:
        out=read_exact(op,CAP)
        err=read_exact(ep,CAP)
    except (OSError,ValueError):
        raise PushHold("git-stream") from None
    need(rc==0 and not err,"git-result")
    # Keep the exact existing receipt grammar. In this selected source
    # retired means known original direct terminal/reap, not group absence.
    return out,{"stdout_bytes":len(out),"stdout_sha256":hashlib.sha256(out).hexdigest(),
                "stderr_bytes":0,"rc":rc,"retired":True}

def verify_push(environment, *, material_gate=None, route_gate=None, static_raw=None, route_raw=None):
    # This function is called only after exact first-party source admission
    # and before supplier token/download. It reads no user credentials.
    try:
        need(all(environment.get(k)==v for k,v in {
            "RUNNER_ENVIRONMENT":"github-hosted","RUNNER_OS":"Linux","RUNNER_ARCH":"X64",
            "GITHUB_REPOSITORY":REPO,"GITHUB_REF":BRANCH,"GITHUB_EVENT_NAME":"push",
            "GITHUB_RUN_ATTEMPT":"1"}.items()),"environment")
        route=(material_gate is not None, route_gate is not None,
               static_raw is not None, route_raw is not None)
        need(all(route) or not any(route),"route-policy")
        dynamic=all(route)
        if dynamic:
            need(environment.get("GITHUB_ACTOR")==environment.get("GITHUB_TRIGGERING_ACTOR")=="strmt7"
                 and "GH_TOKEN" not in environment and "GITHUB_TOKEN" not in environment,
                 "environment")
        head=environment.get("GITHUB_SHA")
        need(vid(head) and head==environment.get("GITHUB_WORKFLOW_SHA"),"environment")
        temporary=Path(environment.get("RUNNER_TEMP",""))
        workspace=Path(environment.get("GITHUB_WORKSPACE",""))
        path=Path(environment.get("GITHUB_EVENT_PATH",""))
        need(temporary.is_absolute() and workspace.is_absolute() and temporary.resolve(strict=True)==temporary
             and workspace.resolve(strict=True)==workspace and not temporary.is_relative_to(workspace)
             and not workspace.is_relative_to(temporary) and workspace.is_dir() and temporary.is_dir()
             and not (workspace/".git").is_symlink() and (workspace/".git").is_dir(),"source-root")
        need(path.is_absolute() and path.is_relative_to(temporary) and path.resolve(strict=True)==path
             and path.is_file() and not path.is_symlink(),"event-path")
        try:
            event=read_exact(path,CAP)
        except (OSError,PushHold):
            raise PushHold("event-extent") from None
        parsed=strict_event(event)
        before=parsed.get("before")
        claim=event_claim(parsed,head,before)
        git=Path("/usr/bin/git")
        git_sha=tool(git)
        work=Path(tempfile.mkdtemp(prefix="flitz-clang-push-admission-",dir=temporary))
        home=work/"home"
        home.mkdir(mode=0o700)
        receipts=[]
        def one(label,args):
            raw,row=git_command(git,args,workspace,home,work,label)
            receipts.append(row)
            return raw
        need(one("head",["rev-parse","--verify","HEAD"])==(head+"\n").encode("ascii"),"git-head")
        current=one("head-commit",["cat-file","commit",head])
        previous=one("before-commit",["cat-file","commit",before])
        changed=one("changed",["diff-tree","--no-commit-id","--name-only","-z","-r","--no-renames",
                               "--no-ext-diff","--no-textconv",before,head])
        if dynamic:
            # Two complete native tree rosters, not GitHub's truncated path
            # filter or event arrays. The classifier independently verifies
            # every directory identity and the exact leaf-diff roster.
            current_tree=one("head-tree",["ls-tree","-r","-t","-z","--full-tree",head])
            before_tree=one("before-tree",["ls-tree","-r","-t","-z","--full-tree",before])
            result=route_gate.classify(current,previous,head,before,changed,
                                       current_tree,before_tree,static_raw,route_raw,
                                       material_gate,sys.modules[__name__],require_automatic=True)
        elif before==APPROVED_BEFORE:
            result=commit_join(current,previous,head,before,APPROVED_BEFORE_TREE,changed,APPROVED_PATHS)
        else:
            result=current_commit_join(current,previous,head,before,changed)
        need(read_exact(path,CAP)==event,"event-post")
        need(tool(git)==git_sha,"git-post")
        need(len(receipts)==(6 if dynamic else 4),"git-result")
        return {"schema":"flitz-fs-clang-public-push/2" if dynamic else "flitz-fs-clang-public-push/1",
                "claim":claim,"result":result,
                "event_sha256":hashlib.sha256(event).hexdigest(),"git_sha256":git_sha,"commands":receipts,
                "scope":"NATIVE_ROUTE_ONLY_BEFORE_SUPPLIER" if dynamic else "PILOT_ONLY_BEFORE_SUPPLIER",
                "repository_coverage":"UNASSESSED"}
    except PushHold:
        raise
    except (OSError,ValueError,TypeError,KeyError,subprocess.SubprocessError):
        raise PushHold("unexpected") from None


# Exact source-bound unittest roster for already authenticated immutable first-party fixtures.
# This helper is independent of native push admission and does not load candidate modules.
MAX_SOURCE = 1024 * 1024
MAX_TESTS = 256
MAX_SUITE_DEPTH = 4
MAX_SUITE_NODES = 2 * MAX_TESTS + 1
_IDENTIFIER = re.compile(r"[A-Za-z_][A-Za-z0-9_]*\Z")
_TEST_NAME = re.compile(r"test_[a-z0-9_]+\Z")
_BLOCKED_METHODS = frozenset({
    "__init__", "__new__", "__call__", "__getattribute__", "__getattr__",
    "__setattr__", "__delattr__", "__repr__", "__str__", "shortDescription",
    "id", "run", "countTestCases", "defaultTestResult", "_callTestMethod",
    "_callSetUp", "_callTearDown", "_callCleanup",
})


class RosterError(ValueError):
    """Fixed closed failure class; no fixture content or test output."""


def _roster_need(ok, reason):
    if not ok:
        raise RosterError(reason)


def source_roster(raw, class_name):
    """Direct literal test methods only; no discovered or inherited additions."""
    _roster_need(type(raw) is bytes and 0 < len(raw) <= MAX_SOURCE, "SOURCE_EXTENT")
    _roster_need(type(class_name) is str and _IDENTIFIER.fullmatch(class_name) is not None,
         "CLASS_NAME")
    try:
        tree = ast.parse(raw, filename="<reviewed fixture>", mode="exec")
    except (SyntaxError, ValueError, RecursionError):
        raise RosterError("SOURCE_AST") from None
    classes = [n for n in tree.body if type(n) is ast.ClassDef]
    _roster_need(len(classes) == 1, "CLASS_ROSTER")
    node = classes[0]
    _roster_need(node.name == class_name and not node.decorator_list and not node.keywords
         and not getattr(node, "type_params", []) and len(node.bases) == 1,
         "CLASS_SHAPE")
    base = node.bases[0]
    _roster_need(type(base) is ast.Attribute and base.attr == "TestCase"
         and type(base.value) is ast.Name and base.value.id == "unittest",
         "CLASS_BASE")
    _roster_need(not any(isinstance(n, (ast.FunctionDef, ast.AsyncFunctionDef))
                 and n.name == "load_tests" for n in tree.body), "LOAD_TESTS")
    methods = [n for n in node.body
               if isinstance(n, (ast.FunctionDef, ast.AsyncFunctionDef))]
    names = [n.name for n in methods]
    _roster_need(len(names) == len(set(names)) and not _BLOCKED_METHODS.intersection(names),
         "METHOD_ROSTER")
    selected = []
    for method in methods:
        if not method.name.startswith("test"):
            continue
        _roster_need(type(method) is ast.FunctionDef
             and _TEST_NAME.fullmatch(method.name) is not None
             and not method.decorator_list and not getattr(method, "type_params", []),
             "TEST_SHAPE")
        args = method.args
        _roster_need(not args.posonlyargs and [a.arg for a in args.args] == ["self"]
             and not args.kwonlyargs and not args.defaults and not args.kw_defaults
             and args.vararg is None and args.kwarg is None, "TEST_ARGS")
        selected.append(method.name)
    _roster_need(0 < len(selected) <= MAX_TESTS, "TEST_COUNT")
    return tuple(sorted(selected))


def _bind(raw, fixture, class_name):
    names = source_roster(raw, class_name)
    _roster_need(type(fixture) is types.ModuleType and "load_tests" not in vars(fixture),
         "MODULE_SHAPE")
    module_name = fixture.__name__
    _roster_need(type(module_name) is str and 0 < len(module_name) <= 128
         and all(_IDENTIFIER.fullmatch(p) is not None for p in module_name.split(".")),
         "MODULE_NAME")
    _roster_need(sys.modules.get(module_name) is fixture, "MODULE_REGISTRY")
    klass = vars(fixture).get(class_name)
    _roster_need(type(klass) is type and klass.__name__ == class_name
         and klass.__qualname__ == class_name and klass.__module__ == module_name
         and klass.__bases__ == (unittest.TestCase,), "RUNTIME_CLASS")
    test_classes = [v for v in vars(fixture).values()
                    if type(v) is type and issubclass(v, unittest.TestCase)]
    _roster_need(len(test_classes) == 1 and test_classes[0] is klass, "RUNTIME_CLASSES")
    direct = vars(klass)
    _roster_need(not _BLOCKED_METHODS.intersection(direct)
         and tuple(sorted(k for k in direct if k.startswith("test"))) == names,
         "RUNTIME_METHODS")
    functions = {}
    bad_flags = (inspect.CO_VARARGS | inspect.CO_VARKEYWORDS | inspect.CO_GENERATOR
                 | inspect.CO_COROUTINE | inspect.CO_ASYNC_GENERATOR)
    for name in names:
        fn = direct[name]
        _roster_need(type(fn) is types.FunctionType and fn.__name__ == name
             and fn.__qualname__ == class_name + "." + name
             and fn.__module__ == module_name and fn.__code__.co_name == name
             and fn.__code__.co_argcount == 1 and fn.__code__.co_posonlyargcount == 0
             and fn.__code__.co_kwonlyargcount == 0
             and not fn.__code__.co_flags & bad_flags
             and fn.__defaults__ is None and fn.__kwdefaults__ is None,
             "RUNTIME_METHOD_SHAPE")
        functions[name] = fn
    expected = tuple(module_name + "." + class_name + "." + name for name in names)
    return klass, functions, expected


def _leaf_id(test, klass, functions):
    _roster_need(type(test) is klass, "LEAF_CLASS")
    name = test._testMethodName
    _roster_need(type(name) is str and name in functions, "LEAF_METHOD")
    method = getattr(test, name)
    _roster_need(type(method) is types.MethodType and method.__self__ is test
         and method.__func__ is functions[name], "LEAF_IDENTITY")
    expected = klass.__module__ + "." + klass.__qualname__ + "." + name
    identifier = test.id()
    _roster_need(type(identifier) is str and identifier == expected, "LEAF_ID")
    return expected


def _suite_leaves(suite, klass, functions, expected):
    """Only stock TestSuite containers; bound exact leaf identities once."""
    todo = [(suite, 0)]
    suites = set()
    leaves = {}
    identifiers = []
    count = 0
    while todo:
        node, depth = todo.pop()
        count += 1
        _roster_need(count <= MAX_SUITE_NODES and depth <= MAX_SUITE_DEPTH, "SUITE_BOUNDS")
        if type(node) is unittest.TestSuite:
            _roster_need(id(node) not in suites and type(node._tests) is list
                 and 0 < len(node._tests) <= MAX_TESTS, "SUITE_CONTAINER")
            suites.add(id(node))
            _roster_need(len(todo) + len(node._tests) <= MAX_SUITE_NODES, "SUITE_BOUNDS")
            todo.extend((child, depth + 1) for child in reversed(node._tests))
            continue
        _roster_need(len(leaves) < MAX_TESTS and id(node) not in leaves, "LEAF_DUPLICATE")
        identifier = _leaf_id(node, klass, functions)
        leaves[id(node)] = (node, identifier)
        identifiers.append(identifier)
    _roster_need(tuple(sorted(identifiers)) == expected, "LEAF_ROSTER")
    return leaves


class _Trace:
    """One exact top-level owner per start/success/stop; subtests are not leaves."""
    def __init__(self, expected):
        _roster_need(type(expected) is tuple and 0 < len(expected) <= MAX_TESTS
             and all(type(i) is str and i for i in expected)
             and expected == tuple(sorted(set(expected))), "TRACE_EXPECTED")
        self.expected = expected
        self.active = None
        self.started = set()
        self.succeeded = set()
        self.stopped = set()

    def start(self, identifier):
        _roster_need(self.active is None and identifier in self.expected
             and identifier not in self.started, "START_ROSTER")
        self.active = identifier
        self.started.add(identifier)

    def success(self, identifier):
        _roster_need(self.active is not None and self.active == identifier
             and identifier not in self.succeeded,
             "SUCCESS_ROSTER")
        self.succeeded.add(identifier)

    def subtest(self, identifier):
        _roster_need(self.active is not None and self.active == identifier
             and identifier not in self.succeeded, "SUBTEST_OWNER")

    def stop(self, identifier):
        _roster_need(self.active is not None and self.active == identifier
             and identifier not in self.stopped,
             "STOP_ROSTER")
        self.stopped.add(identifier)
        self.active = None

    def complete(self):
        want = set(self.expected)
        _roster_need(self.active is None and self.started == self.succeeded == self.stopped == want,
             "TRACE_INCOMPLETE")


def run_closed_fixture(raw, fixture, class_name, *, stream=None, verbosity=2):
    """Run exactly the source AST leaf roster through stock unittest machinery.

    Return a count and canonical ID digest only after exact successful retirement
    of every leaf, immutable runtime method binding and no skipped/error result.
    The caller separately owns the exact source pin and execution custody.
    """
    _roster_need(type(verbosity) is int and verbosity in (0, 1, 2), "VERBOSITY")
    klass, functions, expected = _bind(raw, fixture, class_name)
    loader = unittest.TestLoader()
    _roster_need(type(loader) is unittest.TestLoader and loader.suiteClass is unittest.TestSuite
         and loader.testMethodPrefix == "test"
         and tuple(loader.getTestCaseNames(klass)) == tuple(sorted(functions)),
         "LOADER_NAMES")
    suite = loader.loadTestsFromTestCase(klass)
    _roster_need(not loader.errors, "LOADER_ERRORS")
    leaves = _suite_leaves(suite, klass, functions, expected)
    trace = _Trace(expected)

    def identifier(test):
        entry = leaves.get(id(test))
        _roster_need(entry is not None and entry[0] is test, "RESULT_OWNER")
        actual = _leaf_id(test, klass, functions)
        _roster_need(actual == entry[1], "RESULT_IDENTITY")
        return actual

    class ClosedResult(unittest.TextTestResult):
        def startTest(self, test):
            trace.start(identifier(test))
            super().startTest(test)

        def addSuccess(self, test):
            trace.success(identifier(test))
            super().addSuccess(test)

        def addSubTest(self, test, subtest, err):
            trace.subtest(identifier(test))
            super().addSubTest(test, subtest, err)

        def stopTest(self, test):
            trace.stop(identifier(test))
            super().stopTest(test)

    runner = unittest.TextTestRunner(stream=stream, verbosity=verbosity,
                                     failfast=False, resultclass=ClosedResult)
    result = runner.run(suite)
    _roster_need(type(result) is ClosedResult and result.testsRun == len(expected)
         and result.wasSuccessful() and not result.shouldStop and not result.skipped
         and not result.failures and not result.errors and not result.expectedFailures
         and not result.unexpectedSuccesses, "RESULT_INCOMPLETE")
    trace.complete()
    repeated_klass, repeated_functions, repeated_expected = _bind(raw, fixture, class_name)
    _roster_need(repeated_klass is klass and repeated_expected == expected
         and all(repeated_functions[k] is fn for k, fn in functions.items()),
         "METHOD_REPEAT")
    encoded = ("\n".join(expected) + "\n").encode("ascii")
    return {"tests": len(expected), "sourceBytes": len(raw),
            "sourceSHA256": hashlib.sha256(raw).hexdigest(),
            "rosterSHA256": hashlib.sha256(encoded).hexdigest()}
