"""Exact same-run hosted native PLAN source sidecar, no provider or target execution."""
import base64,enum,hashlib,importlib.machinery,importlib.util,io,json,os,re,resource,signal,stat,subprocess,sys,types,unittest,unittest.mock
from pathlib import Path
MIB=1024**2
HOLD=78
UNKNOWN=79
EXPECTED_PARENT='f2004a78b13817b1cd2da6e6ea36b4b0686e0d9c'
PY=Path("/usr/bin/python3.14")
GIT=Path("/usr/bin/git")
STOCK={str(PY):(7468968,"be9a2a5eada8c89c1c399fdfb8397179e877c20d8db0739c802f726d4d0e69fd"),
       str(GIT):(4771424,"8fb7c4c2a0e5ec847626098c2a375ff01d6a9e5f81352e3ae56f30b41ec850cd")}
PINS={'tools/ci/native_plan_evidence/flitz_fs_native_adjudication_plan.py': [6745, 'cc0857c79cfe7b7678ed08dcaca282181767d73ec70278182de1782dbabbe3a3', 'f7c2bf90a9bafed36929a4943c64f0f3677e5c8c', '664c443d1e17ce94ff2671f2cba7adad10578731a1d024b9e0b653596a6fb630'], 'tools/ci/native_plan_evidence/flitz_fs_native_plan_source.py': [7251, '6dd238a055c2913efbb235276a1f6c6a3a573cf8c882ebb24b6f55b753f60095', '54afe01bb033bfb9b02958cecc4557d82609566c', '48e30a08f1b81a5c0dffafc477de761e302a26acb60110314e8e4986faba08ee'], 'tools/ci/native_plan_evidence/flitz_workflow_evidence_gate.py': [8568, 'eb0ad550670a89dc427e0e9807fbe073f18a490c1a87ddaf457456d6530450e0', '35f4aaf96b660a64e7762a03691b3ac10ad6e81c', '728a9bab93e98dd87976dc83a5e4eacbf7d2c641a075f562f651597df3d66f41'], 'tools/ci/native_plan_evidence/test_flitz_fs_native_adjudication_plan.py': [8963, 'f767122e618dfca77702adc850e852bf0cf30c4ad509f7b8bd0d2f0bb3fb8910', 'a61993a647f39454caeec84e045a8fd3484dc27e', '988ba39d0f5002b381ca51f76055199be6e3bec473bb281d9326c96507f44bfc'], 'tools/ci/native_plan_evidence/test_flitz_fs_native_plan_source.py': [5862, '6c2a2a94d87d722c297be2d6b961fb49b17d0bba5c4cb721ca36797f5c02e314', '4f6149fd19eab0bedf313ea89b0cb8f7d849f10d', 'd200f44350cfaf3697fb1cdcb52ca3573ae96f743fc4da1e1c0dc4777e641271'], 'tools/ci/native_plan_evidence/test_flitz_workflow_evidence_gate.py': [10575, '7a11282eb3c6653d3fce49ea0c69944cfa08d58a31f62c7ae3bdbc2fcb4b174b', '29e699f8d52737db2b06b7975761796e7ea5a55d', '559719f5c96bc932077a3ba0b6cf93bec52ac75d868ba1170c5edc11b54ea003'], 'tools/ci/native_plan_evidence/test_host_plan_source.py': [21030, 'dfe7037c3482125142abe6e537b0c77053e5b21ab07cd168ce33d852b06967cb', 'b4084663638aff50ef41456263c3c854330e979f', '3b1efc8c56d3c625db4b0563501aeca4e638b8c383c85d4642473ebde6cbc0e2']}
CONFIG_PIN=[6672, '2e93ec46263be204ee36e8a7ee1a508927d236cabf826284a238d76b0ca00d6f', '6ec1163f858562bfbc7f64d3d40b1ee4772c81b0', 'b946ab9c7bfe6dee38f0334810696291904260f11859789a712ebee7c6cf8b94']
WORKTREE_DISABLED = b"[core]\n\tsparseCheckout = false\n\tsparseCheckoutCone = false\n[index]\n\tsparse = false\n"
TEST_IDS=['test_flitz_workflow_evidence_gate.EvidenceGateTests.test_canonical_duplicate_nonfinite_wrong_pin_and_bound', 'test_flitz_workflow_evidence_gate.EvidenceGateTests.test_current_identity_and_plan_digest_no_relabel', 'test_flitz_workflow_evidence_gate.EvidenceGateTests.test_distinct_complete_proof_envelopes_wrong_slot_and_replay', 'test_flitz_workflow_evidence_gate.EvidenceGateTests.test_duplicate_foreign_job_or_wrong_run_refused', 'test_flitz_workflow_evidence_gate.EvidenceGateTests.test_exact_two_distinct_workflows_and_matrix_complete', 'test_flitz_workflow_evidence_gate.EvidenceGateTests.test_expected_skip_needs_exact_event_predicate_proof', 'test_flitz_workflow_evidence_gate.EvidenceGateTests.test_expected_skip_unexpected_execution_not_credit', 'test_flitz_workflow_evidence_gate.EvidenceGateTests.test_failure_dominates_missing_and_pending', 'test_flitz_workflow_evidence_gate.EvidenceGateTests.test_plan_cannot_equate_distinct_workflow_run_or_empty_required', 'test_flitz_workflow_evidence_gate.EvidenceGateTests.test_required_matrix_missing_not_hidden_by_green_upload', 'test_flitz_workflow_evidence_gate.EvidenceGateTests.test_shared_skip_predicate_allowed_distinct_job_envelopes_no_credit', 'test_flitz_workflow_evidence_gate.EvidenceGateTests.test_skipped_neutral_cancel_unknown_pending_required_non_success', 'test_flitz_workflow_evidence_gate.EvidenceGateTests.test_untyped_success_without_exact_receipt_refused', 'test_flitz_workflow_evidence_gate.EvidenceGateTests.test_wrong_kind_even_with_success_not_credit', 'test_flitz_fs_native_adjudication_plan.FSNativePlanTests.test_all_recurring_supplement_roles_and_exact_one_historical_skip', 'test_flitz_fs_native_adjudication_plan.FSNativePlanTests.test_config_prehash_type_extent_raw_framed_and_git_address', 'test_flitz_fs_native_adjudication_plan.FSNativePlanTests.test_exact_five_config_lanes_three_enabled_and_six_matrix_slots', 'test_flitz_fs_native_adjudication_plan.FSNativePlanTests.test_full_synthetic_plan_and_typed_observations_pass_no_credit', 'test_flitz_fs_native_adjudication_plan.FSNativePlanTests.test_impossible_historical_pilot_not_recurring_skip', 'test_flitz_fs_native_adjudication_plan.FSNativePlanTests.test_matrix_missing_duplicate_reordered_extra_wrong_os_even_repinned', 'test_flitz_fs_native_adjudication_plan.FSNativePlanTests.test_missing_supplement_and_actual_failed_build_are_not_green_upload', 'test_flitz_fs_native_adjudication_plan.FSNativePlanTests.test_repin_config_changed_enabled_platform_missing_or_added_refused', 'test_flitz_fs_native_adjudication_plan.FSNativePlanTests.test_wrong_event_run_or_workflow_pin_and_hard_unbound', 'test_flitz_fs_native_plan_source.PlanSourceTests.test_exact_existing_needs_matrix_and_separate_preterminal_sidecar_no_job_or_coverage_claim', 'test_flitz_fs_native_plan_source.PlanSourceTests.test_independent_authority_wrong_event_run_source_or_typed_rejoin_refuses', 'test_flitz_fs_native_plan_source.PlanSourceTests.test_output_repin_extra_payload_bounded_wire_and_false_terminal_refusals', 'test_flitz_fs_native_plan_source.PlanSourceTests.test_prehash_raw_shape_pin_extent_source_and_actual_matrix_drift', 'test_host_plan_source.HostPlanSource.test_checkout_disabled_worktree_optional_exact_and_drift', 'test_host_plan_source.HostPlanSource.test_exact_runner_output_role_and_invalid_path_before_contact', 'test_host_plan_source.HostPlanSource.test_fixed_native_tree_and_scoped_source_vector_only', 'test_host_plan_source.HostPlanSource.test_git_auxiliary_fixed_absence_original_nested_parent_drift', 'test_host_plan_source.HostPlanSource.test_git_config_exact_original_private_copy_before_contact', 'test_host_plan_source.HostPlanSource.test_git_head_index_drift_before_child_or_capture', 'test_host_plan_source.HostPlanSource.test_git_head_index_original_per_child_pre_post', 'test_host_plan_source.HostPlanSource.test_git_memfd_original_distinct_inodes_before_launch_or_body', 'test_host_plan_source.HostPlanSource.test_output_exact_original_fd_write_eof_close_or_empty_refusal', 'test_host_plan_source.HostPlanSource.test_output_original_nonempty_wrong_owner_and_link_refuse_before_open', 'test_host_plan_source.HostPlanSource.test_output_roles_canonical_base64_digest_and_no_payload_or_injection', 'test_host_plan_source.HostPlanSource.test_worktree_exact_summary_binds_source_proof_no_extension']
PHASE="unbound"
STICKY=False

class Role(enum.Enum):
    GATE = ('flitz_workflow_evidence_gate', 'tools/ci/native_plan_evidence/flitz_workflow_evidence_gate.py')
    PLAN = ('flitz_fs_native_adjudication_plan', 'tools/ci/native_plan_evidence/flitz_fs_native_adjudication_plan.py')
    SOURCE = ('flitz_fs_native_plan_source', 'tools/ci/native_plan_evidence/flitz_fs_native_plan_source.py')
    GATE_TEST = ('test_flitz_workflow_evidence_gate', 'tools/ci/native_plan_evidence/test_flitz_workflow_evidence_gate.py')
    PLAN_TEST = ('test_flitz_fs_native_adjudication_plan', 'tools/ci/native_plan_evidence/test_flitz_fs_native_adjudication_plan.py')
    SOURCE_TEST = ('test_flitz_fs_native_plan_source', 'tools/ci/native_plan_evidence/test_flitz_fs_native_plan_source.py')
    HOST_TEST = ('test_host_plan_source', 'tools/ci/native_plan_evidence/test_host_plan_source.py')

class FixedHeldLoader(importlib.machinery.SourceFileLoader):
    def __init__(self, role, row):
        need(type(role) is Role and type(row) is list and len(row) == 5)
        name, path = role.value
        need(path in PINS and row[0].is_absolute() and row[0].parts[-len(Path(path).parts):] == Path(path).parts)
        super().__init__(name, str(row[0]))
        self.role, self.row, self.used, self.code = role, row, False, None

    def get_data(self, path):
        # The verified held source is the only permitted body; neither pyc nor fallback source.
        raise ValueError("fixed-loader-no-reopen")

    def get_code(self, fullname):
        name, path = self.role.value
        need(fullname == name == self.name and not self.used and self.code is None)
        self.used = True
        rejoin(self.row)
        body = self.row[4]
        need(type(body) is bytes and pin(body) == PINS[path])
        code = compile(body, str(self.row[0]), "exec", dont_inherit=True, optimize=0)
        need(type(code) is types.CodeType and code.co_filename == str(self.row[0]))
        rejoin(self.row)
        self.code = code
        return code

def fixed_load(roles, role):
    need(type(role) is Role)
    name, path = role.value
    need(name not in sys.modules and set(roles) == set(PINS) and path in roles)
    row = roles[path]
    loader = FixedHeldLoader(role, row)
    spec = importlib.util.spec_from_file_location(name, str(row[0]), loader=loader)
    need(type(spec) is importlib.machinery.ModuleSpec and spec.name == name and spec.loader is loader
        and spec.origin == str(row[0]) and spec.has_location and spec.submodule_search_locations is None)
    obj = importlib.util.module_from_spec(spec)
    need(type(obj) is types.ModuleType and obj.__spec__ is spec and obj.__loader__ is loader
        and obj.__name__ == name and obj.__file__ == str(row[0]) and name not in sys.modules)
    sys.modules[name] = obj
    loader.exec_module(obj)
    need(loader.used is True and type(loader.code) is types.CodeType and loader.code.co_filename == str(row[0])
        and sys.modules.get(name) is obj and obj.__spec__ is spec and obj.__loader__ is loader
        and obj.__name__ == name and obj.__file__ == str(row[0]))
    rejoin(row)
    return obj

def need(ok):
    if not ok:raise ValueError("fixed-native-plan-source-refusal")

def unknown():
    try:print("FS_NATIVE_PLAN_SOURCE_UNKNOWN phase="+PHASE+" successor=NO",flush=True)
    finally:os._exit(79)

def pin(body):
    frame=b"blob "+str(len(body)).encode("ascii")+b"\0"+body
    return [len(body),hashlib.sha256(body).hexdigest(),
            hashlib.sha1(frame,usedforsecurity=False).hexdigest(),hashlib.sha256(frame).hexdigest()]

def mark(x):
    return (x.st_dev,x.st_ino,x.st_mode,x.st_nlink,x.st_uid,x.st_gid,x.st_size,x.st_ctime_ns,x.st_mtime_ns)

def identity(x):return x[:3]+x[4:6]

def chain(path,expected=None,mutable=None):
    need(path.is_absolute() and ".." not in path.parts)
    parts=tuple(reversed((path,*path.parents)));out=[]
    if expected is not None:need(len(expected)<=len(parts) and tuple(p for p,_ in expected)==parts[:len(expected)])
    for i,p in enumerate(parts):
        for admitted,original in out:need(mark(admitted.lstat())==original)
        m=mark(p.lstat())
        need(stat.S_ISDIR(m[2]) and m[4] in (0,os.geteuid()) and not m[2]&0o7022)
        if expected is not None and i<len(expected):
            old=expected[i][1]
            need(identity(m)==identity(old) if p==mutable else m==old)
        out.append((p,m))
    return tuple(out)

def named(path,parents):
    chain(path.parent,parents)
    return mark(path.lstat())

def read_held(path,parents,uid,cap,expected=None):
    global STICKY
    m=named(path,parents)
    need(stat.S_ISREG(m[2]) and m[3]==1 and m[4]==uid and not m[2]&0o7022
        and bool(m[2]&stat.S_IRUSR) and 0<m[6]<=cap and (expected is None or m==expected))
    STICKY=True
    fd=os.open(path,os.O_RDONLY|os.O_NOFOLLOW|os.O_NONBLOCK|os.O_CLOEXEC)
    need(mark(os.fstat(fd))==m==named(path,parents))
    b=os.pread(fd,m[6]+1,0)
    need(len(b)==m[6] and os.pread(fd,m[6]+1,0)==b and os.pread(fd,1,m[6])==b""
        and mark(os.fstat(fd))==m==named(path,parents))
    return [path,parents,m,fd,b]

def rejoin(row,body=True):
    path,parents,m,fd,b=row
    need(named(path,parents)==m==mark(os.fstat(fd)))
    if body:need(os.pread(fd,m[6]+1,0)==b and os.pread(fd,1,m[6])==b"" and m==mark(os.fstat(fd))==named(path,parents))

def close(row):
    rejoin(row,True)
    p,parents,m,fd,b=row
    os.close(fd)
    try:os.fstat(fd)
    except OSError as exc:need(exc.errno==9)
    else:need(False)
    need(named(p,parents)==m)

def stock(path):
    extent,digest=STOCK[str(path)]
    parents=chain(path.parent);original=named(path,parents)
    need(stat.S_ISREG(original[2]) and original[3]==1 and original[4]==0 and original[6]==extent
        and not original[2]&0o7022 and original[2]&0o111 and not os.access(path,os.W_OK,effective_ids=True))
    row=read_held(path,parents,0,extent,original)
    need(row[2]==original and hashlib.sha256(row[4]).hexdigest()==digest)
    return row

def canonical(body):
    def pairs(xs):
        result={}
        for k,v in xs:need(k not in result);result[k]=v
        return result
    def invalid(_):raise ValueError("nonfinite")
    return json.loads(body,object_pairs_hook=pairs,parse_constant=invalid)

def capacity(temp):
    rows=[x for x in Path("/proc/meminfo").read_text().splitlines() if x.startswith("MemAvailable:")]
    need(len(rows)==1 and re.fullmatch(r"MemAvailable:\s+[0-9]+ kB",rows[0]))
    fs=os.statvfs(temp)
    need(int(rows[0].split()[1])>=4*1024*1024 and fs.f_bavail*fs.f_frsize>=2*1024*MIB and 0<=os.getloadavg()[0]<=8.0)

def git_env():
    return {"PATH":"/usr/bin:/bin","LANG":"C.UTF-8","LC_ALL":"C.UTF-8","TZ":"UTC","HOME":"/dev/null",
        "GIT_CONFIG_NOSYSTEM":"1","GIT_CONFIG_GLOBAL":"/dev/null","GIT_CONFIG_COUNT":"0",
        "GIT_NO_REPLACE_OBJECTS":"1","GIT_NO_LAZY_FETCH":"1","GIT_TERMINAL_PROMPT":"0","GIT_OPTIONAL_LOCKS":"0","GIT_ALLOW_PROTOCOL":""}

def capture_origins(originals):
    need(type(originals) is list and len(originals)==2)
    need(all(type(m) is tuple and len(m)==9 and all(type(v) is int for v in m)
        and m[0]>=0 and m[1]>0 and stat.S_ISREG(m[2]) and m[3]==0
        and m[4]==os.geteuid() and m[6]==0 for m in originals))
    need(originals[0][:2]!=originals[1][:2])


def capture_pair(out,err,cap,originals):
    # Both original held capture identities, extents and bounds before either body.
    need(type(cap) is int and 0<cap<=128*1024 and type(originals) is list and len(originals)==2 and type(out) is int and type(err) is int and out>=3 and err>=3 and out!=err)
    capture_origins(originals)
    fds=(out,err);limits=(cap,65536)
    final=[mark(os.fstat(fd)) for fd in fds]
    need(final[0][:2]!=final[1][:2])
    for m,old,limit in zip(final,originals,limits,strict=True):
        need(stat.S_ISREG(m[2]) and m[:6]==old[:6] and 0<=m[6]<=limit and old[6]==0)
    vals=[]
    for fd,m in zip(fds,final,strict=True):
        need(mark(os.fstat(out))==final[0] and mark(os.fstat(err))==final[1])
        b=os.pread(fd,m[6]+1,0)
        need(len(b)==m[6] and os.pread(fd,m[6]+1,0)==b and os.pread(fd,1,m[6])==b"" and mark(os.fstat(fd))==m)
        vals.append(b)
    need(mark(os.fstat(out))==final[0] and mark(os.fstat(err))==final[1])
    for fd in fds:
        os.close(fd)
        try:os.fstat(fd)
        except OSError as exc:need(exc.errno==9)
        else:need(False)
    return vals

def admit_git_args(args,cwd,cap):
    need(type(args) is list and all(type(x) is str and "\0" not in x for x in args)
        and isinstance(cwd,Path) and cwd.is_absolute() and ".." not in cwd.parts
        and type(cap) is int)
    if cap==128*1024:
        need(re.fullmatch(r"flitz-native-plan-source-[1-9][0-9]{0,19}",cwd.name)
            and args==["config","--file",str(cwd/"config.ini"),"--no-includes","--null","--list"])
        return
    need(cap==16384 and cwd.name==cwd.parent.name=="FlitzFS")
    prefix=["--git-dir="+str(cwd/".git"),"--work-tree="+str(cwd),"--literal-pathspecs"]
    paths=sorted(set(PINS)|{HOST_PATH,CONFIG_PATH,WORKFLOW_PATH})
    need(args[:3]==prefix and args[3:] in (
        ["rev-parse","--verify","HEAD"],["rev-parse","--verify","HEAD^{tree}"],["rev-parse","--show-object-format=storage"],
        ["ls-tree","-r","-z","--full-tree","HEAD","--",*paths],
        ["ls-files","--stage","-z","--",*paths]))

def direct_git(args,cwd,gitrow,headrow,indexrow,wt,aux,configrow,copyrow=None,cap=16384):
    global STICKY
    admit_git_args(args,cwd,cap)
    rejoin(headrow);rejoin(indexrow);worktree_rejoin(wt);git_config_rejoin(aux,cwd,cap,configrow,copyrow)
    rejoin(gitrow,False);STICKY=True;proc=None;terminal=False;wait_active=False;original_pid=None
    def limits():
        resource.setrlimit(resource.RLIMIT_FSIZE,(2*MIB,2*MIB));resource.setrlimit(resource.RLIMIT_CPU,(20,20));resource.setrlimit(resource.RLIMIT_CORE,(0,0))
    try:
        out=os.memfd_create("native-plan-git-out",os.MFD_CLOEXEC);err=os.memfd_create("native-plan-git-err",os.MFD_CLOEXEC)
        need(type(out) is int and type(err) is int and out>=3 and err>=3 and out!=err)
        originals=[mark(os.fstat(fd)) for fd in (out,err)]
        capture_origins(originals)
        rejoin(headrow);rejoin(indexrow);worktree_rejoin(wt);git_config_rejoin(aux,cwd,cap,configrow,copyrow);rejoin(gitrow,False)
        proc=subprocess.Popen([str(GIT),*args],cwd=cwd,env=git_env(),stdin=subprocess.DEVNULL,
            stdout=out,stderr=err,start_new_session=True,close_fds=True,preexec_fn=limits)
        original_pid=proc.pid;need(type(original_pid) is int and original_pid>1)
        wait_active=True
        rc=proc.wait(timeout=25);terminal=True;wait_active=False
        need(type(rc) is int and 0<=rc<=255 and rc!=79 and type(proc.pid) is int and proc.pid==original_pid)
        try:os.killpg(original_pid,0)
        except ProcessLookupError:pass
        else:need(False)
        rejoin(headrow);rejoin(indexrow);worktree_rejoin(wt);git_config_rejoin(aux,cwd,cap,configrow,copyrow);rejoin(gitrow,False)
        vals=capture_pair(out,err,cap,originals)
    except subprocess.TimeoutExpired:
        # Only the actual owned direct wait timeout admits one positive preterminal cleanup.
        if proc is not None and wait_active and not terminal and type(original_pid) is int and original_pid>1:
            try:
                if type(proc.pid) is int and proc.pid==original_pid and proc.poll() is None and os.getpgid(original_pid)==original_pid:
                    need(type(proc.pid) is int and proc.pid==original_pid)
                    os.killpg(original_pid,signal.SIGTERM);proc.wait(timeout=5)
            except BaseException:pass
        unknown()
    except BaseException:
        unknown()
    rejoin(headrow);rejoin(indexrow);worktree_rejoin(wt);git_config_rejoin(aux,cwd,cap,configrow,copyrow);rejoin(gitrow,False);need(rc==0 and vals[1]==b"")
    return vals[0]

ORDINARY_KEYS={
    "core.repositoryformatversion":{"0"},"core.filemode":{"true","false"},"core.bare":{"false"},
    "core.logallrefupdates":{"true","false"},"core.ignorecase":{"false"},"core.symlinks":{"true","false"},
    "core.autocrlf":{"false","input"},"core.sparsecheckout":{"false"},"core.sparsecheckoutcone":{"false"},
    "gc.auto":{"0"},"remote.origin.fetch":{"+refs/heads/*:refs/remotes/origin/*"},
    "branch.main.remote":{"origin"},"branch.main.merge":{"refs/heads/main"}}

def config_admission(raw):
    need(type(raw) is bytes and 0<len(raw)<=128*1024 and raw.endswith(b"\0"))
    rows={}
    for record in raw[:-1].split(b"\0"):
        key,sep,value=record.partition(b"\n")
        need(sep==b"\n" and 0<len(key)<=256 and len(value)<=4096 and not any(c<32 or c>126 for c in key+value))
        k=key.decode("ascii");v=value.decode("ascii")
        need(re.fullmatch(r"[a-z0-9]+(?:\.[A-Za-z0-9][A-Za-z0-9._/-]*)+",k) and k==k.lower() and k not in rows)
        need(k!="extensions.worktreeconfig")  # Never admit the enabling extension.
        allowed={"https://github.com/"+REPO,"https://github.com/"+REPO+".git"} if k=="remote.origin.url" else ORDINARY_KEYS.get(k)
        need(allowed is not None and v in allowed);rows[k]=v
    need(rows.get("core.repositoryformatversion")=="0" and rows.get("core.bare")=="false"
        and "remote.origin.url" in rows and "remote.origin.fetch" in rows
        and (("branch.main.remote" in rows)==("branch.main.merge" in rows)))

def write_private_config(base,stage,body):
    need(type(body) is bytes and 0<len(body)<=128*1024)
    chain(base,stage)
    config=base/"config.ini"
    fd=os.open(config,os.O_RDWR|os.O_CREAT|os.O_EXCL|os.O_NOFOLLOW|os.O_NONBLOCK|os.O_CLOEXEC,0o400)
    stage=chain(base,stage,mutable=base)
    original=mark(os.fstat(fd))
    need(stat.S_ISREG(original[2]) and stat.S_IMODE(original[2])==0o400 and original[3]==1
        and original[4]==os.geteuid() and original[6]==0 and named(config,stage)==original)
    need(os.pread(fd,1,0)==b"" and mark(os.fstat(fd))==original==named(config,stage))
    need(os.write(fd,body)==len(body));os.fsync(fd)
    final=mark(os.fstat(fd))
    need(final[:6]==original[:6] and final[6]==len(body) and final==named(config,stage))
    need(os.pread(fd,len(body)+1,0)==body and os.pread(fd,len(body)+1,0)==body and os.pread(fd,1,len(body))==b""
        and mark(os.fstat(fd))==final==named(config,stage))
    os.close(fd)
    try:os.fstat(fd)
    except OSError as exc:need(exc.errno==9)
    else:need(False)
    need(named(config,stage)==final)
    return stage,final

def worktree_rejoin(owner):
    need(type(owner) is tuple and len(owner)==3)
    path,parents,row=owner
    need(type(path) is type(Path("/")) and path.name=="config.worktree" and path.parent.name==".git" and type(parents) is tuple)
    chain(path.parent,parents)
    if row is None:
        try:named(path,parents)
        except FileNotFoundError:pass
        else:need(False)
        chain(path.parent,parents)
    else:
        need(type(row) is list and len(row)==5 and row[0]==path and row[1]==parents and row[4]==WORKTREE_DISABLED)
        rejoin(row)
    return owner

def worktree_admission(git,parents):
    # The exact pinned checkout disables sparse mode, then removes the enabling extension.
    # Do not let Git parse this inactive file: admit the one pristine disabled wire, or absence.
    path=git/"config.worktree"
    chain(git,parents)
    try:original=named(path,parents)
    except FileNotFoundError:
        return worktree_rejoin((path,parents,None))
    need(original[6]==len(WORKTREE_DISABLED))
    row=read_held(path,parents,os.geteuid(),len(WORKTREE_DISABLED),original)
    need(row[4]==WORKTREE_DISABLED)
    return worktree_rejoin((path,parents,row))

def worktree_summary_valid(value):
    need(type(value) is dict and set(value)=={"state","pin4"})
    need((value["state"]=="absent" and type(value["state"]) is str and value["pin4"] is None)
        or (value["state"]=="disabled-exact" and type(value["state"]) is str and type(value["pin4"]) is list and value["pin4"]==pin(WORKTREE_DISABLED)))

def worktree_retire(owner):
    _,_,row=worktree_rejoin(owner)
    result={"state":"absent","pin4":None}
    if row is not None:
        result={"state":"disabled-exact","pin4":pin(row[4])}
        close(row)
    else:worktree_rejoin(owner)
    worktree_summary_valid(result)
    return result

def git_auxiliary_admission(git,git_rows):
    need(type(git) is type(Path("/")) and git.name==".git" and type(git_rows) is tuple)
    info_rows=chain(git/"objects"/"info",git_rows)
    return git_auxiliary_rejoin((git,git_rows,info_rows))


def git_auxiliary_rejoin(aux):
    need(type(aux) is tuple and len(aux)==3)
    git,git_rows,info_rows=aux
    need(type(git) is type(Path("/")) and git.is_absolute() and ".." not in git.parts and git.name==".git"
        and type(git_rows) is tuple and bool(git_rows) and git_rows[-1][0]==git
        and type(info_rows) is tuple and len(info_rows)==len(git_rows)+2 and info_rows[:len(git_rows)]==git_rows
        and tuple(p for p,_ in info_rows[-2:])==(git/"objects",git/"objects"/"info"))
    # Join the original nested directory marks, not a fresh admissible-looking
    # replacement; absence is checked only at these four fixed names.
    need(chain(git,git_rows)==git_rows and chain(git/"objects"/"info",info_rows)==info_rows)
    for leaf in ("commondir","gitdir","objects/info/alternates","objects/info/http-alternates"):
        p=git/leaf;parents=git_rows if p.parent==git else info_rows
        need(chain(p.parent,parents)==parents)
        try:p.lstat()
        except FileNotFoundError:pass
        else:need(False)
        need(chain(p.parent,parents)==parents)
    need(chain(git/"objects"/"info",info_rows)==info_rows)
    return aux


def git_config_rejoin(aux,cwd,cap,configrow,copyrow):
    need(type(aux) is tuple and len(aux)==3 and type(aux[0]) is type(Path("/")) and aux[0].name==".git")
    git,git_rows,_=aux
    need(type(configrow) is list and len(configrow)==5 and configrow[0]==git/"config"
        and configrow[1]==git_rows and type(configrow[4]) is bytes and 0<len(configrow[4])<=128*1024)
    if cap==128*1024:
        need(type(copyrow) is list and len(copyrow)==5 and copyrow[0]==cwd/"config.ini"
            and type(copyrow[1]) is tuple and bool(copyrow[1]) and copyrow[1][-1][0]==cwd
            and type(copyrow[4]) is bytes and copyrow[4]==configrow[4])
    else:
        need(type(cap) is int and cap==16384 and cwd==git.parent and copyrow is None)
    git_auxiliary_rejoin(aux);rejoin(configrow)
    if copyrow is not None:rejoin(copyrow)


def private_config(root,root_rows,temp,temp_rows,run,gitrow,git_rows,headrow,indexrow,wt,aux):
    git=root/".git";need(chain(git,git_rows)==git_rows)
    rejoin(headrow);rejoin(indexrow)
    git_auxiliary_rejoin(aux);worktree_rejoin(wt)
    row=read_held(git/"config",git_rows,os.geteuid(),128*1024)
    base=temp/("flitz-native-plan-source-"+run)
    chain(temp,temp_rows)
    try:base.lstat()
    except FileNotFoundError:pass
    else:need(False)
    base.mkdir(mode=0o700)
    newtemp=chain(temp,temp_rows,mutable=temp);stage=chain(base,newtemp)
    need(stat.S_IMODE(stage[-1][1][2])==0o700 and stage[-1][1][4]==os.geteuid())
    config=base/"config.ini";stage,m=write_private_config(base,stage,row[4])
    copyrow=read_held(config,stage,os.geteuid(),128*1024,m)
    need(copyrow[4]==row[4])
    rejoin(row);rejoin(copyrow)
    raw=direct_git(["config","--file",str(config),"--no-includes","--null","--list"],base,gitrow,headrow,indexrow,wt,aux,row,copyrow,128*1024)
    rejoin(row);rejoin(copyrow);worktree_rejoin(wt);config_admission(raw);close(copyrow);worktree_rejoin(wt)
    return git_rows,row,base,stage

OUTPUT_CAP=65536
CONFIG_PATH="tools/ci/flitz_coverage_config.json"
WORKFLOW_PATH=".github/workflows/flitz-coverage.yml"
HOST_PATH="tools/ci/native_plan_evidence/host_plan_source.py"
REPO="strmt7/FlitzFS"


def wire(value):
    return json.dumps(value,ensure_ascii=True,sort_keys=True,separators=(",",":"),allow_nan=False).encode("ascii")+b"\n"


def digest(body):
    return hashlib.sha256(body).hexdigest()


def context(env):
    need(re.fullmatch(r"[a-f0-9]{40}",EXPECTED_PARENT) and EXPECTED_PARENT!="0"*40)
    need(sys.executable==str(PY) and sys.version_info[:3]==(3,14,4)
        and sys.flags.isolated==sys.flags.no_site==sys.flags.dont_write_bytecode==1 and sys.flags.optimize==0)
    need(env.get("CI")==env.get("GITHUB_ACTIONS")=="true" and env.get("RUNNER_ENVIRONMENT")=="github-hosted"
        and env.get("RUNNER_OS")=="Linux" and env.get("RUNNER_ARCH")=="X64"
        and env.get("ImageVersion")=="20261220.41.1" and env.get("ImageOS")=="ubuntu26")
    need(env.get("GITHUB_REPOSITORY")==REPO and env.get("GITHUB_REPOSITORY_ID")=="1449269445"
        and env.get("GITHUB_REPOSITORY_OWNER_ID")=="28989754" and env.get("GITHUB_EVENT_NAME")=="push"
        and env.get("GITHUB_REF")=="refs/heads/main" and env.get("GITHUB_RUN_ATTEMPT")=="1"
        and env.get("GITHUB_ACTOR")==env.get("GITHUB_TRIGGERING_ACTOR")=="strmt7"
        and env.get("GITHUB_JOB")=="native-plan-source-evidence"
        and env.get("FLITZ_PUSH_BEFORE")==EXPECTED_PARENT and env.get("FLITZ_PUSH_FORCED")=="false"
        and env.get("FLITZ_PLAN_RESULT")=="success")
    head=env.get("GITHUB_SHA","");run=env.get("GITHUB_RUN_ID","")
    need(re.fullmatch(r"[a-f0-9]{40}",head) and head not in (EXPECTED_PARENT,"0"*40)
        and env.get("GITHUB_WORKFLOW_SHA")==env.get("FLITZ_PUSH_AFTER")==head and re.fullmatch(r"[1-9][0-9]{0,19}",run))
    need(not any(k in env for k in ("GH_TOKEN","GITHUB_TOKEN","CODECOV_TOKEN","CC_TOKEN","ACTIONS_ID_TOKEN_REQUEST_TOKEN","ACTIONS_ID_TOKEN_REQUEST_URL","ACTIONS_RUNTIME_TOKEN","SYSTEM_ACCESSTOKEN")))
    need(not any(k.startswith("ACTIONS_ID_TOKEN_REQUEST_") for k in env))
    matrix=env.get("FLITZ_PLAN_MATRIX")
    need(type(matrix) is str and 0<len(matrix)<=4096 and matrix.isascii()
        and all(32<=ord(c)<127 for c in matrix))
    root=Path(env["GITHUB_WORKSPACE"]);temp=Path(env["RUNNER_TEMP"])
    need(root.is_absolute() and temp.is_absolute() and str(root)==env["GITHUB_WORKSPACE"] and str(temp)==env["RUNNER_TEMP"]
        and ".." not in root.parts and ".." not in temp.parts and root==Path.cwd()
        and root.name==root.parent.name=="FlitzFS" and temp.name=="_temp" and temp.parent==root.parent.parent and os.getuid()==os.geteuid()>0)
    return root,temp,head,run,matrix.encode("ascii")


def output_path(env,temp):
    value=env.get("GITHUB_OUTPUT")
    need(type(value) is str and 0<len(value)<=4096)
    p=Path(value)
    need(p.is_absolute() and str(p)==value and ".." not in p.parts
        and p.parent==temp/"_runner_file_commands"
        and re.fullmatch(r"set_output_[0-9a-f]{8}(?:-[0-9a-f]{4}){3}-[0-9a-f]{12}",p.name))
    return p


def birth_output(env,temp,temp_rows):
    global STICKY
    p=output_path(env,temp)
    parents=chain(p.parent,temp_rows);m=named(p,parents)
    need(stat.S_ISREG(m[2]) and m[3]==1 and m[4]==os.geteuid() and m[6]==0
        and not m[2]&0o7022 and m[2]&0o600==0o600)
    STICKY=True
    fd=os.open(p,os.O_RDWR|os.O_NOFOLLOW|os.O_NONBLOCK|os.O_CLOEXEC)
    need(type(fd) is int and fd>=3 and m==mark(os.fstat(fd))==named(p,parents))
    need(os.pread(fd,1,0)==b"" and m==mark(os.fstat(fd))==named(p,parents))
    return [p,parents,m,fd]


def retire_output(row,body):
    need(type(row) is list and len(row)==4 and (body is None or type(body) is bytes and 0<len(body)<=OUTPUT_CAP))
    p,parents,m,fd=row
    need(type(fd) is int and fd>=3 and m==named(p,parents)==mark(os.fstat(fd))
        and m[6]==0 and m[3]==1 and stat.S_ISREG(m[2]) and m[4]==os.geteuid()
        and not m[2]&0o7022 and m[2]&0o600==0o600)
    need(os.pread(fd,1,0)==b"" and m==mark(os.fstat(fd))==named(p,parents))
    final=m
    if body is not None:
        need(os.write(fd,body)==len(body));os.fsync(fd)
        final=mark(os.fstat(fd))
        need(final[:6]==m[:6] and final[6]==len(body) and final==named(p,parents))
        need(os.pread(fd,len(body)+1,0)==body and os.pread(fd,len(body)+1,0)==body
            and os.pread(fd,1,len(body))==b"" and final==mark(os.fstat(fd))==named(p,parents))
    os.close(fd)
    try:os.fstat(fd)
    except OSError as exc:need(exc.errno==9)
    else:need(False)
    need(named(p,parents)==final)
    return final[6]


def output_body(receipt_outputs,authority_raw,authority_digest):
    need(type(receipt_outputs) is dict and set(receipt_outputs)=={"plan_source_b64","plan_source_sha256"}
        and type(authority_raw) is bytes and 0<len(authority_raw)<=16384 and digest(authority_raw)==authority_digest)
    payload={**receipt_outputs,"plan_source_authority_b64":base64.b64encode(authority_raw).decode("ascii"),
             "plan_source_authority_sha256":authority_digest}
    for key,value in payload.items():
        need(type(value) is str)
        if key.endswith("_b64"):
            need(0<len(value)<=21848 and re.fullmatch(r"[A-Za-z0-9+/]+={0,2}",value))
            decoded=base64.b64decode(value,validate=True)
            corresponding=key[:-4]+"_sha256"
            need(0<len(decoded)<=16384 and base64.b64encode(decoded).decode("ascii")==value
                and digest(decoded)==payload[corresponding])
        else:
            need(re.fullmatch(r"[a-f0-9]{64}",value))
    raw="".join(k+"="+payload[k]+"\n" for k in sorted(payload)).encode("ascii")
    need(0<len(raw)<=OUTPUT_CAP)
    return raw


def role_rows(root,root_rows):
    rows={}
    for p,want in sorted(PINS.items()):
        path=root/p;parent=chain(path.parent,root_rows);m=named(path,parent)
        need(m[6]==want[0])
        row=read_held(path,parent,os.geteuid(),want[0],m)
        need(pin(row[4])==want);rows[p]=row
    return rows


def verify_native(root,head,gitrow,git_rows,configrow,proof_pins,headrow,indexrow,wt,aux):
    chain(root/".git",git_rows);rejoin(configrow)
    prefix=["--git-dir="+str(root/".git"),"--work-tree="+str(root),"--literal-pathspecs"]
    def run(args):
        chain(root/".git",git_rows);rejoin(configrow)
        raw=direct_git(prefix+args,root,gitrow,headrow,indexrow,wt,aux,configrow)
        chain(root/".git",git_rows);rejoin(configrow)
        return raw
    need(run(["rev-parse","--verify","HEAD"])==head.encode()+b"\n"
        and run(["rev-parse","--show-object-format=storage"])==b"sha1\n")
    tree=run(["rev-parse","--verify","HEAD^{tree}"])
    need(re.fullmatch(rb"[a-f0-9]{40}\n",tree) and tree!=b"0"*40+b"\n")
    need(set(proof_pins)==set(PINS)|{HOST_PATH,CONFIG_PATH,WORKFLOW_PATH})
    paths=sorted(proof_pins)
    expected_tree=b"".join(("100644 blob "+proof_pins[p][2]+"\t"+p+"\0").encode() for p in paths)
    expected_index=b"".join(("100644 "+proof_pins[p][2]+" 0\t"+p+"\0").encode() for p in paths)
    need(run(["ls-tree","-r","-z","--full-tree","HEAD","--",*paths])==expected_tree
        and run(["ls-files","--stage","-z","--",*paths])==expected_index)
    chain(root/".git",git_rows);rejoin(configrow)
    return tree[:-1].decode("ascii")


def source_authority(event,run,pins,hostpin,configpin,wfpin,event_digest,worktree):
    worktree_summary_valid(worktree)
    need(set(pins)==set(PINS)|{HOST_PATH,CONFIG_PATH,WORKFLOW_PATH}
        and pins[HOST_PATH]==hostpin and pins[CONFIG_PATH]==configpin and pins[WORKFLOW_PATH]==wfpin)
    source_proof=digest(wire({"schema":"flitz-fs-native-plan-held-source-roles-v2",
        "identity":event,"run":run,"roles":pins,"gitNativeObjectFormat":"sha1","rawAndFramedSHA256":True,"worktreeConfig":worktree}))
    stock_proof=digest(wire({"schema":"flitz-fs-native-plan-actual-stock-v1","image":"20261220.41.1",
        "runtime":"CPython-3.14.4-isolated-no-site-no-bytecode",
        "python":list(STOCK[str(PY)]),"git":list(STOCK[str(GIT)])}))
    event_proof=digest(wire({"schema":"flitz-fs-native-plan-actual-event-v1","identity":event,"run":run,
        "eventRawSHA256":event_digest,"originalWorkflowContextVerified":True}))
    return {"schema":"flitz-fs-native-plan-preterminal-authority-v1","identity":event,"run":run,
            "configPin4":configpin,"workflowPin4":wfpin,"sourceOwnerPin4":hostpin,
            "sourceProof":source_proof,"stockProof":stock_proof,"eventProof":event_proof,
            "matrixOutputSource":"NEEDS_PLAN_OUTPUT_MATRIX","sourceRejoin":True}


def controls(roles):
    global PHASE
    PHASE="pure-controls"
    denied=[]
    def audit(event,args):
        if event.startswith(("socket.","subprocess.","ctypes.dl","os.exec","os.spawn","os.posix_spawn","os.fork","os.system")) or event in ("os.kill","os.killpg","os.mkdir","os.remove","os.rmdir","os.rename","os.chmod","os.chown","os.truncate","os.link","os.symlink"):
            denied.append(event);raise RuntimeError("pure-external-call-refused")
        if event=="open" and len(args)==3 and type(args[2]) is int and args[2]&(os.O_WRONLY|os.O_RDWR|os.O_CREAT|os.O_TRUNC|os.O_APPEND):
            denied.append("open-write");raise RuntimeError("pure-write-refused")
    sys.addaudithook(audit)
    G=fixed_load(roles,Role.GATE);P=fixed_load(roles,Role.PLAN);S=fixed_load(roles,Role.SOURCE)
    modules=[fixed_load(roles,r) for r in (Role.GATE_TEST,Role.PLAN_TEST,Role.SOURCE_TEST,Role.HOST_TEST)]
    suite=unittest.TestSuite()
    def flatten(obj):
        if isinstance(obj,unittest.TestSuite):
            for item in obj:yield from flatten(item)
        else:yield obj
    for module in modules:suite.addTests(unittest.defaultTestLoader.loadTestsFromModule(module))
    need([t.id() for t in flatten(suite)]==TEST_IDS and len(TEST_IDS)==len(set(TEST_IDS)))
    result=unittest.TextTestRunner(stream=io.StringIO(),verbosity=0).run(suite)
    need(result.testsRun==len(TEST_IDS) and not result.skipped and not result.expectedFailures and not result.unexpectedSuccesses)
    failed=[t.id() for t,_ in result.failures+result.errors]
    need(all(x in TEST_IDS for x in failed))
    return result.wasSuccessful() and not denied,S,failed,len(denied)


def main(hostrow,hostpin,hostcode):
    global PHASE,STICKY
    root,temp,head,run,matrix=context(os.environ)
    need(type(hostrow) is list and len(hostrow)==5 and hostrow[0]==root/HOST_PATH and pin(hostrow[4])==hostpin
        and HOST_PATH not in PINS and type(hostcode) is types.CodeType and getattr(__loader__,"code",None) is hostcode
        and sys.modules.get(__name__).__dict__ is globals())
    rejoin(hostrow);PHASE="stock-event";root_rows=chain(root);temp_rows=chain(temp);capacity(temp)
    need(temp_rows[-1][1][4]==os.geteuid())
    event_path=temp/"_github_workflow"/"event.json";need(os.environ.get("GITHUB_EVENT_PATH")==str(event_path))
    eventrow=read_held(event_path,chain(event_path.parent,temp_rows),os.geteuid(),16*MIB)
    ev=canonical(eventrow[4]);need(ev["before"]==EXPECTED_PARENT and ev["after"]==head and ev["forced"] is False
        and ev["ref"]=="refs/heads/main" and ev["repository"]["private"] is False and ev["repository"]["full_name"]==REPO
        and type(ev["repository"]["id"]) is int and ev["repository"]["id"]==1449269445
        and type(ev["repository"]["owner"]["id"]) is int and ev["repository"]["owner"]["id"]==28989754
        and ev["sender"]["login"]=="strmt7" and type(ev["sender"]["id"]) is int and ev["sender"]["id"]==28989754)
    event_digest=digest(eventrow[4]);close(eventrow)
    py=stock(PY);git=stock(GIT);rejoin(hostrow)
    PHASE="git-source";git_rows=chain(root/".git",root_rows)
    aux=git_auxiliary_admission(root/".git",git_rows)
    wt=worktree_admission(root/".git",git_rows)
    headrow=read_held(root/".git"/"HEAD",git_rows,os.geteuid(),4096)
    indexrow=read_held(root/".git"/"index",git_rows,os.geteuid(),16*MIB)
    git_rows,configrow,base,stage=private_config(root,root_rows,temp,temp_rows,run,git,git_rows,headrow,indexrow,wt,aux)
    roles=role_rows(root,root_rows)
    cfg=read_held(root/CONFIG_PATH,chain((root/CONFIG_PATH).parent,root_rows),os.geteuid(),65536)
    need(pin(cfg[4])==CONFIG_PIN)
    wf=read_held(root/WORKFLOW_PATH,chain((root/WORKFLOW_PATH).parent,root_rows),os.geteuid(),MIB)
    proof_pins={**PINS,HOST_PATH:hostpin,CONFIG_PATH:pin(cfg[4]),WORKFLOW_PATH:pin(wf[4])}
    tree=verify_native(root,head,git,git_rows,configrow,proof_pins,headrow,indexrow,wt,aux)
    event={"repo":REPO,"head":head,"tree":tree,"before":EXPECTED_PARENT,"event":"PUSH_MAIN_NONFORCED","attempt":1}
    rejoin(headrow);rejoin(indexrow);rejoin(hostrow)
    # Exact current role and original checkout body/NATIVE source joins repeated
    # before the audit-only code loading. No new Git children after it.
    need(verify_native(root,head,git,git_rows,configrow,proof_pins,headrow,indexrow,wt,aux)==tree)
    rejoin(headrow);rejoin(indexrow);rejoin(hostrow)
    for kind,lim in ((resource.RLIMIT_AS,(2<<30,2<<30)),(resource.RLIMIT_FSIZE,(16<<20,16<<20)),(resource.RLIMIT_CPU,(60,60)),(resource.RLIMIT_CORE,(0,0))):resource.setrlimit(kind,lim)
    PHASE="output-birth";out=birth_output(os.environ,temp,chain(temp,temp_rows,mutable=temp))
    ok,source,failed,denied=controls(roles)
    PHASE="final-source"
    # Preserve the exact actual matrix/output, current config/workflow/body
    # and held stock proof until the known closure before any output write.
    git_auxiliary_rejoin(aux);rejoin(configrow)
    worktree=worktree_retire(wt)
    authority=source_authority(event,run,proof_pins,hostpin,pin(cfg[4]),pin(wf[4]),event_digest,worktree)
    auth_raw=wire(authority);auth_digest=digest(auth_raw)
    receipt=None;outbody=None
    if ok:
        receipt,receipt_sha=source.preterminal_source_projection(event,run,cfg[4],wf[4],hostrow[4],
            matrix,auth_raw,auth_digest)
        outbody=output_body(source.source_outputs(receipt,receipt_sha),auth_raw,auth_digest)
    for p,row in reversed(tuple(roles.items())):
        rejoin(row);need(pin(row[4])==PINS[p]);close(row)
    for p,row in ((CONFIG_PATH,cfg),(WORKFLOW_PATH,wf)):
        rejoin(row);need(pin(row[4])==proof_pins[p]);close(row)
    chain(root,root_rows);chain(root/".git",git_rows)
    for row in (indexrow,headrow,configrow,git,py):close(row)
    rejoin(hostrow);need(pin(hostrow[4])==hostpin);close(hostrow)
    PHASE="output-final"
    extent=retire_output(out,outbody);STICKY=False
    if not ok:
        need(extent==0)
        print("FS_NATIVE_PLAN_SOURCE HOLD tests="+str(len(TEST_IDS))+" failedIDs="+",".join(failed)+" audit_denials="+str(denied)+" successor=NO",flush=True)
        return 78
    need(receipt is not None and type(outbody) is bytes and extent==len(outbody))
    print("FS_NATIVE_PLAN_SOURCE PASS tests="+str(len(TEST_IDS))+" matrixSHA256="+digest(matrix)+" receiptBytes="+str(len(receipt))+
        " receiptSHA256="+digest(receipt)+" authoritySHA256="+auth_digest+" tree="+tree+
        " source_roles="+str(len(proof_pins))+" worktree_config="+worktree["state"]+" source_stock_closed=YES provider=NO native16_credit=NO branch=NO",flush=True)
    return 0


def entry(hostrow,hostpin,hostcode):
    global STICKY
    STICKY=True
    try:return main(hostrow,hostpin,hostcode)
    except BaseException:
        if STICKY:unknown()
        print("FS_NATIVE_PLAN_SOURCE HOLD phase="+PHASE+" successor=NO",flush=True)
        return 78
