"""Exact one-shot hosted first-party pure59 and positive line-event qualification."""
import ast,base64,enum,hashlib,importlib.machinery,importlib.util,io,json,os,re,resource,signal,stat,subprocess,sys,threading,types,unittest,unittest.mock
from pathlib import Path
MIB=1024**2
HOLD=78
UNKNOWN=79
EXPECTED_PARENT="b3ccbce34a6cb1e9519b4937d2952fa5486da0ce"
REPO="strmt7/FlitzFS"
PY=Path("/usr/bin/python3.14")
GIT=Path("/usr/bin/git")
STOCK={str(PY):(7468968,"be9a2a5eada8c89c1c399fdfb8397179e877c20d8db0739c802f726d4d0e69fd"),
       str(GIT):(4771424,"8fb7c4c2a0e5ec847626098c2a375ff01d6a9e5f81352e3ae56f30b41ec850cd")}
PINS={'tools/ci/conditional_dev_denominator/conditional_object_db.py': [8172, 'dac333392b387bfff64ed7df83459774e1c69046e45f744855ba249c4616c01a', '9ef46f3571898b336561b277f46482c777816430', '31019e3ed57bb1d46e61aa2582f390683d6abcfe50f0ad34a6c1c136cb0d6241'], 'tools/ci/conditional_dev_denominator/conditional_target_only_config.py': [1870, '0d272c334ae3e458b548a3641b52d1068a89a3ba7ba9dc740825bb7023699ca9', '1c1a7d6202d2fdae7bbf6c8c0ccc1e564cffdd29', 'a0b6b0604e31cd1f2fefb48b03eded736977a78da8de7d318a7324c9a6ebee3b'], 'tools/ci/conditional_dev_denominator/dev_object_db.py': [5908, '847ddc5bf6c908469f8b61f549b0aea9148fb9ae771d7e725802d232fd39bf36', '3430816adc580807eb3238749b4a1b0991ab2b21', 'd8386f365ae3f142f07533b86e5e7db665c26ca4a36921ad6331632579ac51af'], 'tools/ci/conditional_dev_denominator/test_conditional_object_db.py': [8074, '27682c68bb4174f68f80506de83059fdc0fa51e3d495dd6c2188d0d75d674bb6', 'e556bf67dfaaa46d7eea9da36e6eca13f6c3cbcb', 'cdf9d6fa34943f5563d530a5813ddf5859451f49e6c8a9f3c6d4bad8ababfbbb'], 'tools/ci/conditional_dev_denominator/test_dev_object_db.py': [5358, '4435536415f2f44a93dd621173a4f8bc14ae450b6a44f9b0ed1aaa9d3b55d13f', '38dd2eb2cdc0e42a3adc8d5194f80d58d542ae44', '9ba0753be52bbf33518e4970630ffb9869729a98c84a36ce49926f568319c076'], 'tools/ci/conditional_dev_denominator/test_host_neutral.py': [31273, '55f6346d1216a4c12b3c71a69a2f069dd89fd126043b0620511d04cf9072933a', 'bc4ebe0283adb22d8a8e2a4b90ba0b1a2f8497ec', 'c33e930802248436ecb5c8f5c80427d6575560000b8767972521a2db79b76d23'], 'tools/ci/conditional_dev_denominator/test_wrapper.py': [23617, '02268e915a8cd197e51896afe6bb98558cab286ce8e4a0239a185eeb57372299', '22d07dead206032fb19a7622f7a8b4972f2c8a4c', '68716ec038b684d7dcd8b8a824a64e84a540e8c07f40a16fc058eab1defb47c1'], 'tools/ci/conditional_dev_denominator/wrapper.py': [47899, '2237b9fd6d626db11bf27301ee81dd881d313e31a3c244c60699a1ad486dff55', 'ef9ff93dd686794bcb910da770dad7c096cfec16', 'fe4a2567ea9688ed9d6803b4e9347aac90c2cb4de606c14d0088e56baf2597bc']}
HOST_PATH = "tools/ci/conditional_dev_denominator/host_neutral.py"
HOST_IDS = ['test_host_neutral.HostOwner.test_capture_both_pre_admitted_repeat_eof_and_close', 'test_host_neutral.HostOwner.test_capture_original_identity_drift_refuses_before_body', 'test_host_neutral.HostOwner.test_capture_second_extent_rejected_before_first_body', 'test_host_neutral.HostOwner.test_checkout_config_extension_and_roster_refused_finitely', 'test_host_neutral.HostOwner.test_checkout_disabled_worktree_optional_exact_and_drift', 'test_host_neutral.HostOwner.test_fixed_git_vectors_and_wrong_cap_reject_before_stock_or_child', 'test_host_neutral.HostOwner.test_fixed_loader_one_use_code_identity_no_data_fallback', 'test_host_neutral.HostOwner.test_git_native_checkpoints_original_worktree_before_after_and_no_successor', 'test_host_neutral.HostOwner.test_loader_role_and_existing_module_collision_refused_prebody', 'test_host_neutral.HostOwner.test_preterminal_only_positive_owned_cleanup', 'test_host_neutral.HostOwner.test_private_config_birth_foreign_or_nonempty_refuses_before_write', 'test_host_neutral.HostOwner.test_private_config_exact_birth_body_eof_and_close', 'test_host_neutral.HostOwner.test_terminal_reserved_untyped_and_live_never_repoll_or_body', 'test_host_neutral.HostOwner.test_timeout_changed_original_pid_refuses_without_poll', 'test_host_neutral.HostOwner.test_unbound_host_context_refuses_before_paths', 'test_host_neutral.HostOwner.test_unexpected_wait_never_polls_or_captures']
TRACE_IDS = ['test_host_neutral.TraceOwner.test_code_objects_nested_exact_identity_and_positive_lines', 'test_host_neutral.TraceOwner.test_exact_image_profile_known_36_and_41', 'test_host_neutral.TraceOwner.test_foreign_same_filename_and_wrong_globals_never_credit', 'test_host_neutral.TraceOwner.test_image_profile_mismatch_unknown_and_nonstring_refused_preio', 'test_host_neutral.TraceOwner.test_receipt_birth_refuses_nonempty_or_foreign_before_body', 'test_host_neutral.TraceOwner.test_receipt_rejoin_exact_write_close_and_empty_refusal_no_write', 'test_host_neutral.TraceOwner.test_role_pin_duplicate_and_line_bounds_refused', 'test_host_neutral.TraceOwner.test_start_never_replaces_existing_trace_or_profile', 'test_host_neutral.TraceOwner.test_test_sequence_requires_exact_begin_and_end', 'test_host_neutral.TraceOwner.test_trace_guard_requires_exact_callback_and_main_thread']


class Role(enum.Enum):
    CONDITIONAL_DB = ("conditional_object_db", "tools/ci/conditional_dev_denominator/conditional_object_db.py")
    CONDITIONAL_CONFIG = ("conditional_target_only_config", "tools/ci/conditional_dev_denominator/conditional_target_only_config.py")
    DEV_DB = ("dev_object_db", "tools/ci/conditional_dev_denominator/dev_object_db.py")
    WRAPPER = ("wrapper", "tools/ci/conditional_dev_denominator/wrapper.py")
    CONDITIONAL_TEST = ("test_conditional_object_db", "tools/ci/conditional_dev_denominator/test_conditional_object_db.py")
    DEV_TEST = ("test_dev_object_db", "tools/ci/conditional_dev_denominator/test_dev_object_db.py")
    WRAPPER_TEST = ("test_wrapper", "tools/ci/conditional_dev_denominator/test_wrapper.py")
    HOST_TEST = ("test_host_neutral", "tools/ci/conditional_dev_denominator/test_host_neutral.py")


class FixedHeldLoader(importlib.machinery.SourceFileLoader):
    def __init__(self, role, row, recorder=None):
        need(type(role) is Role and type(row) is list and len(row) == 5)
        name, path = role.value
        need(path in PINS and row[0].is_absolute() and row[0].parts[-len(Path(path).parts):] == Path(path).parts)
        super().__init__(name, str(row[0]))
        need(recorder is None or type(recorder) is LineEvents and path in TRACE_ROLES)
        self.role, self.row, self.used, self.code = role, row, False, None
        self.recorder=recorder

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
        if self.recorder is not None:
            obj=sys.modules.get(name)
            need(type(obj) is types.ModuleType and obj.__name__==name and obj.__file__==str(self.row[0])
                and type(obj.__spec__) is importlib.machinery.ModuleSpec and obj.__spec__.loader is self)
            self.recorder.admit(path,self.row,code,obj.__dict__)
        return code


def fixed_load(roles, role, recorder=None):
    need(type(role) is Role)
    name, path = role.value
    need(name not in sys.modules and set(roles) == set(PINS) and path in roles)
    row = roles[path]
    loader = FixedHeldLoader(role, row, recorder)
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


IDS=['test_conditional_object_db.ConditionalObjectDb.test_01_exact_legacy_three_and_unrelated', 'test_conditional_object_db.ConditionalObjectDb.test_02_all_fourteen_block_flags', 'test_conditional_object_db.ConditionalObjectDb.test_03_exact_alias_compiler_and_split_include', 'test_conditional_object_db.ConditionalObjectDb.test_04_roster_missing_duplicate_and_wrong_mode', 'test_conditional_object_db.ConditionalObjectDb.test_05_foreign_selected_output_and_source_aliases', 'test_conditional_object_db.ConditionalObjectDb.test_06_exact_generated_output_wire', 'test_conditional_object_db.ConditionalObjectDb.test_07_exact_source_directory_compiler', 'test_conditional_object_db.ConditionalObjectDb.test_08_wrong_flags_and_shell_tokens', 'test_conditional_object_db.ConditionalObjectDb.test_09_include_order_and_extra_missing', 'test_conditional_object_db.ConditionalObjectDb.test_10_unrelated_structure_and_duplicate', 'test_conditional_object_db.ConditionalObjectDb.test_11_exact_vector_only_owned_output_change', 'test_conditional_object_db.ConditionalObjectDb.test_12_forged_vector_repin_refused', 'test_conditional_object_db.ConditionalObjectDb.test_13_vector_scope_path_and_pin_refused', 'test_conditional_object_db.ConditionalObjectDb.test_14_input_types_roots_and_compiler', 'test_dev_object_db.DevObjectDB.test_clean_original_absolute_source_output', 'test_dev_object_db.DevObjectDB.test_compat_no_cross_flags', 'test_dev_object_db.DevObjectDB.test_compat_original_off', 'test_dev_object_db.DevObjectDB.test_compat_original_on', 'test_dev_object_db.DevObjectDB.test_distinct_unrelated_row_no_execution', 'test_dev_object_db.DevObjectDB.test_duplicate_and_missing_selected', 'test_dev_object_db.DevObjectDB.test_forged_hash_or_short_output', 'test_dev_object_db.DevObjectDB.test_lexical_parent_output_rejected', 'test_dev_object_db.DevObjectDB.test_private_transform_no_other_change', 'test_dev_object_db.DevObjectDB.test_repin_wrong_vector_rejected', 'test_dev_object_db.DevObjectDB.test_unknown_macro_and_extra_flag', 'test_dev_object_db.DevObjectDB.test_wrong_command_absolute_o_rejected', 'test_dev_object_db.DevObjectDB.test_wrong_include_order', 'test_dev_object_db.DevObjectDB.test_wrong_source_and_directory', 'test_dev_object_db.DevObjectDB.test_wrong_standard_warning', 'test_wrapper.Wire.test_all_five_distinct_plan_shapes_and_pins', 'test_wrapper.Wire.test_all_five_receipts_exact_union_no_double_count', 'test_wrapper.Wire.test_exact_bounded_zlib_and_eof', 'test_wrapper.Wire.test_exact_event_role_and_no_credential_names', 'test_wrapper.Wire.test_exact_stock_profile_identity_and_children', 'test_wrapper.Wire.test_held_reader_preopen_refusal_and_sticky_unknown_after_open', 'test_wrapper.Wire.test_hold_finite_terminal_marker_only', 'test_wrapper.Wire.test_inert_event_before_io', 'test_wrapper.Wire.test_known_no_records_explicit_no_fake_zero', 'test_wrapper.Wire.test_line_and_roster_refusals', 'test_wrapper.Wire.test_original_ancestor_root_first_before_deeper_contact', 'test_wrapper.Wire.test_original_thread_permission_not_forced_emitted_flag', 'test_wrapper.Wire.test_pre_mutation_held_event_unknown_never_downgrades', 'test_wrapper.Wire.test_receipt_identity_exact_schema_no_payload_or_policy', 'test_wrapper.Wire.test_source_pin_and_extent_before_capture_body', 'test_wrapper.Owner.test_natural_known_group_closed_source_and_capture_one_use', 'test_wrapper.Owner.test_terminal_live_or_ambiguous_group_no_successor', 'test_wrapper.Owner.test_terminal_untyped_or_79_never_repoll_or_capture', 'test_wrapper.Owner.test_timeout_only_positive_original_group_signal_then_unknown']
PHASE="unbound"
STICKY=False
def need(ok):
    if not ok:raise ValueError("fixed-pure59-refusal")
def unknown():
    try:print("FS_CONDITIONAL_DEV_HOSTED_PURE_UNKNOWN phase="+PHASE+" successor=NO",flush=True)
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
def image_profile(osname,image,profile):
    # Distinct exact labels; each still requires independent LIVE stock and
    # source/owner gates. An image version is not a binary/runtime proof.
    profiles={"20261214.36.1":"ubuntu26-cp3144-git-36.1",
              "20261220.41.1":"ubuntu26-cp3144-git-41.1"}
    need(type(osname) is type(image) is type(profile) is str and osname=="ubuntu26"
        and image in profiles and profiles[image]==profile)
    return image,profile

def context(env):
    # The source carrier must not reach path, stock or repository I/O while unbound.
    need(re.fullmatch(r"[a-f0-9]{40}",EXPECTED_PARENT) and EXPECTED_PARENT!="0"*40)
    need(sys.executable==str(PY) and sys.version_info[:3]==(3,14,4) and sys.flags.isolated==sys.flags.no_site==sys.flags.dont_write_bytecode==1 and sys.flags.optimize==0)
    image,profile=image_profile(env.get("ImageOS"),env.get("ImageVersion"),env.get("FLITZ_CONDITIONAL_DEV_IMAGE_PROFILE"))
    need(env.get("CI")==env.get("GITHUB_ACTIONS")=="true" and env.get("RUNNER_ENVIRONMENT")=="github-hosted"
        and env.get("RUNNER_OS")=="Linux" and env.get("RUNNER_ARCH")=="X64")
    need(env.get("GITHUB_REPOSITORY")==REPO and env.get("GITHUB_REPOSITORY_ID")=="1449269445"
        and env.get("GITHUB_REPOSITORY_OWNER_ID")=="28989754" and env.get("GITHUB_EVENT_NAME")=="push"
        and env.get("GITHUB_REF")=="refs/heads/main" and env.get("GITHUB_RUN_ATTEMPT")=="1"
        and env.get("GITHUB_ACTOR")==env.get("GITHUB_TRIGGERING_ACTOR")=="strmt7"
        and env.get("GITHUB_JOB")=="conditional-dev-owner-pure59"
        and env.get("FLITZ_PUSH_BEFORE")==EXPECTED_PARENT and env.get("FLITZ_PUSH_FORCED")=="false")
    head=env.get("GITHUB_SHA","");run=env.get("GITHUB_RUN_ID","")
    need(re.fullmatch(r"[a-f0-9]{40}",head) and head not in (EXPECTED_PARENT,"0"*40)
        and env.get("GITHUB_WORKFLOW_SHA")==env.get("FLITZ_PUSH_AFTER")==head and re.fullmatch(r"[1-9][0-9]{0,19}",run))
    need(not any(k in env for k in ("GH_TOKEN","GITHUB_TOKEN","CODECOV_TOKEN","CC_TOKEN","ACTIONS_ID_TOKEN_REQUEST_TOKEN","ACTIONS_ID_TOKEN_REQUEST_URL","ACTIONS_RUNTIME_TOKEN","SYSTEM_ACCESSTOKEN")))
    need(not any(k.startswith("ACTIONS_ID_TOKEN_REQUEST_") for k in env))
    root=Path(env["GITHUB_WORKSPACE"]);temp=Path(env["RUNNER_TEMP"])
    need(root.is_absolute() and temp.is_absolute() and str(root)==env["GITHUB_WORKSPACE"] and str(temp)==env["RUNNER_TEMP"]
        and ".." not in root.parts and ".." not in temp.parts and root==Path.cwd()
        and root.name==root.parent.name=="FlitzFS" and temp.name=="_temp" and temp.parent==root.parent.parent and os.getuid()==os.geteuid()>0)
    return root,temp,head,run,image,profile
def capacity(temp):
    rows=[x for x in Path("/proc/meminfo").read_text().splitlines() if x.startswith("MemAvailable:")]
    need(len(rows)==1 and re.fullmatch(r"MemAvailable:\s+[0-9]+ kB",rows[0]))
    fs=os.statvfs(temp)
    need(int(rows[0].split()[1])>=4*1024*1024 and fs.f_bavail*fs.f_frsize>=2*1024*MIB and 0<=os.getloadavg()[0]<=8.0)
def git_env():
    return {"PATH":"/usr/bin:/bin","LANG":"C.UTF-8","LC_ALL":"C.UTF-8","TZ":"UTC","HOME":"/dev/null",
        "GIT_CONFIG_NOSYSTEM":"1","GIT_CONFIG_GLOBAL":"/dev/null","GIT_CONFIG_COUNT":"0",
        "GIT_NO_REPLACE_OBJECTS":"1","GIT_NO_LAZY_FETCH":"1","GIT_TERMINAL_PROMPT":"0","GIT_OPTIONAL_LOCKS":"0","GIT_ALLOW_PROTOCOL":""}
def capture_pair(out,err,cap,originals):
    # Both original held capture identities, extents and bounds before either body.
    need(type(cap) is int and 0<cap<=128*1024 and type(originals) is list and len(originals)==2 and type(out) is int and type(err) is int and out>=3 and err>=3 and out!=err)
    fds=(out,err);limits=(cap,65536)
    final=[mark(os.fstat(fd)) for fd in fds]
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
        need(re.fullmatch(r"flitz-conditional-dev-pure59-[1-9][0-9]{0,19}",cwd.name)
            and args==["config","--file",str(cwd/"config.ini"),"--no-includes","--null","--list"])
        return
    need(cap==16384 and cwd.name==cwd.parent.name=="FlitzFS")
    prefix=["--git-dir="+str(cwd/".git"),"--work-tree="+str(cwd),"--literal-pathspecs"]
    paths=sorted(set(PINS)|{HOST_PATH})
    need(args[:3]==prefix and args[3:] in (
        ["rev-parse","--verify","HEAD"],["rev-parse","--show-object-format=storage"],
        ["ls-tree","-r","-z","--full-tree","HEAD","--",*paths],
        ["ls-files","--stage","-z","--",*paths]))


def direct_git(args,cwd,gitrow,cap=16384):
    global STICKY
    admit_git_args(args,cwd,cap)
    rejoin(gitrow,False);STICKY=True;proc=None;terminal=False;wait_active=False;original_pid=None
    def limits():
        resource.setrlimit(resource.RLIMIT_FSIZE,(2*MIB,2*MIB));resource.setrlimit(resource.RLIMIT_CPU,(20,20));resource.setrlimit(resource.RLIMIT_CORE,(0,0))
    try:
        out=os.memfd_create("pure59-git-out",os.MFD_CLOEXEC);err=os.memfd_create("pure59-git-err",os.MFD_CLOEXEC)
        need(type(out) is int and type(err) is int and out>=3 and err>=3 and out!=err)
        originals=[mark(os.fstat(fd)) for fd in (out,err)]
        need(all(stat.S_ISREG(m[2]) and m[3]==0 and m[4]==os.geteuid() and m[6]==0 for m in originals))
        rejoin(gitrow,False)
        proc=subprocess.Popen([str(GIT),*args],cwd=cwd,env=git_env(),stdin=subprocess.DEVNULL,
            stdout=out,stderr=err,start_new_session=True,close_fds=True,preexec_fn=limits)
        original_pid=proc.pid;need(type(original_pid) is int and original_pid>1)
        wait_active=True
        rc=proc.wait(timeout=25);terminal=True;wait_active=False
        need(type(rc) is int and 0<=rc<=255 and rc!=79 and type(proc.pid) is int and proc.pid==original_pid)
        try:os.killpg(original_pid,0)
        except ProcessLookupError:pass
        else:need(False)
        rejoin(gitrow,False)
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
    rejoin(gitrow,False);need(rc==0 and vals[1]==b"")
    return vals[0]
ORDINARY_KEYS={
    "core.repositoryformatversion":{"0"},"core.filemode":{"true","false"},"core.bare":{"false"},
    "core.logallrefupdates":{"true","false"},"core.ignorecase":{"false"},"core.symlinks":{"true","false"},
    "core.autocrlf":{"false","input"},"core.sparsecheckout":{"false"},"core.sparsecheckoutcone":{"false"},
    "gc.auto":{"0"},"remote.origin.fetch":{"+refs/heads/*:refs/remotes/origin/*"},
    "branch.main.remote":{"origin"},"branch.main.merge":{"refs/heads/main"}}
WORKTREE_DISABLED = b"[core]\n\tsparseCheckout = false\n\tsparseCheckoutCone = false\n[index]\n\tsparse = false\n"
GIT_PHASES = ('git-config-parents', 'git-config-forbidden-path', 'git-worktree-disabled', 'git-config-original', 'git-config-stage', 'git-config-write', 'git-config-copy', 'git-config-child', 'git-config-wire', 'git-config-record', 'git-config-key', 'git-config-extension', 'git-config-value', 'git-config-required', 'git-config-final', 'git-head-index-held', 'git-native-head', 'git-native-format', 'git-native-tree', 'git-native-index', 'git-native-final', 'git-worktree-final')

def git_phase(code):
    global PHASE
    need(type(code) is str and code in GIT_PHASES)
    PHASE=code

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

def config_admission(raw):
    git_phase("git-config-wire")
    need(type(raw) is bytes and 0<len(raw)<=128*1024 and raw.endswith(b"\0"))
    rows={}
    for record in raw[:-1].split(b"\0"):
        git_phase("git-config-record")
        key,sep,value=record.partition(b"\n")
        need(sep==b"\n" and 0<len(key)<=256 and len(value)<=4096 and not any(c<32 or c>126 for c in key+value))
        k=key.decode("ascii");v=value.decode("ascii")
        git_phase("git-config-key")
        need(re.fullmatch(r"[a-z0-9]+(?:\.[A-Za-z0-9][A-Za-z0-9._/-]*)+",k) and k==k.lower() and k not in rows)
        if k=="extensions.worktreeconfig":
            git_phase("git-config-extension");need(False)
        git_phase("git-config-value")
        allowed={"https://github.com/"+REPO,"https://github.com/"+REPO+".git"} if k=="remote.origin.url" else ORDINARY_KEYS.get(k)
        need(allowed is not None and v in allowed);rows[k]=v
    git_phase("git-config-required")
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


def private_config(root,root_rows,temp,temp_rows,run,gitrow):
    git_phase("git-config-parents")
    git=root/".git";git_rows=chain(git,root_rows)
    git_phase("git-config-forbidden-path")
    for leaf in ("commondir","gitdir","objects/info/alternates","objects/info/http-alternates"):
        p=git/leaf;chain(p.parent,git_rows)
        try:p.lstat()
        except FileNotFoundError:pass
        else:need(False)
    git_phase("git-worktree-disabled")
    wt=worktree_admission(git,git_rows)
    git_phase("git-config-original")
    row=read_held(git/"config",git_rows,os.geteuid(),128*1024)
    git_phase("git-config-stage")
    base=temp/("flitz-conditional-dev-pure59-"+run)
    chain(temp,temp_rows)
    try:base.lstat()
    except FileNotFoundError:pass
    else:need(False)
    base.mkdir(mode=0o700)
    newtemp=chain(temp,temp_rows,mutable=temp);stage=chain(base,newtemp)
    need(stat.S_IMODE(stage[-1][1][2])==0o700 and stage[-1][1][4]==os.geteuid())
    git_phase("git-config-write")
    config=base/"config.ini";stage,m=write_private_config(base,stage,row[4])
    git_phase("git-config-copy")
    copyrow=read_held(config,stage,os.geteuid(),128*1024,m)
    need(copyrow[4]==row[4])
    git_phase("git-config-child")
    worktree_rejoin(wt)
    raw=direct_git(["config","--file",str(config),"--no-includes","--null","--list"],base,gitrow,128*1024)
    worktree_rejoin(wt);rejoin(row);rejoin(copyrow)
    # This command reads only the private explicit --file with --no-includes.
    # The base exact allowlist rejects extensions.worktreeConfig before any Git sees the repository.
    config_admission(raw)
    git_phase("git-config-final")
    close(copyrow);worktree_rejoin(wt)
    return git_rows,row,base,stage,wt
def verify_native(root,head,gitrow,git_rows,configrow,proof_pins,wt):
    git_phase("git-native-head")
    chain(root/".git",git_rows);rejoin(configrow);worktree_rejoin(wt)
    prefix=["--git-dir="+str(root/".git"),"--work-tree="+str(root),"--literal-pathspecs"]
    def run(phase,args):
        git_phase(phase)
        chain(root/".git",git_rows);rejoin(configrow);worktree_rejoin(wt)
        raw=direct_git(prefix+args,root,gitrow)
        chain(root/".git",git_rows);rejoin(configrow);worktree_rejoin(wt)
        return raw
    need(run("git-native-head",["rev-parse","--verify","HEAD"])==head.encode()+b"\n")
    need(run("git-native-format",["rev-parse","--show-object-format=storage"])==b"sha1\n")
    need(set(proof_pins)==set(PINS)|{HOST_PATH})
    paths=sorted(proof_pins)
    expected_tree=b"".join(("100644 blob "+proof_pins[p][2]+"\t"+p+"\0").encode() for p in paths)
    expected_index=b"".join(("100644 "+proof_pins[p][2]+" 0\t"+p+"\0").encode() for p in paths)
    need(run("git-native-tree",["ls-tree","-r","-z","--full-tree","HEAD","--",*paths])==expected_tree)
    need(run("git-native-index",["ls-files","--stage","-z","--",*paths])==expected_index)
    git_phase("git-native-final")
    chain(root/".git",git_rows);rejoin(configrow);worktree_rejoin(wt)

# Exact positive line-event scope. Test bodies are deliberately not registered.
TRACE_ROLES=tuple(sorted((Role.CONDITIONAL_DB.value[1],Role.CONDITIONAL_CONFIG.value[1],
    Role.DEV_DB.value[1],Role.WRAPPER.value[1],HOST_PATH)))
TRACE_CAP=256*1024

class LineEvents:
    def __init__(self,root,proof_pins):
        need(isinstance(root,Path) and root.is_absolute() and ".." not in root.parts
            and type(proof_pins) is dict and set(proof_pins)==set(PINS)|{HOST_PATH})
        self.root=root;self.pins={p:list(proof_pins[p]) for p in TRACE_ROLES}
        self.roles={};self.codes={}
        self.owner=threading.current_thread();self.thread=threading.get_ident()
        need(self.owner is threading.main_thread())
        self.active=False;self.callback=self._trace
        self.started=[];self.stopped=[]
    def admit(self,path,row,code,namespace):
        need(path in TRACE_ROLES and path not in self.roles and type(row) is list and len(row)==5
            and row[0]==self.root/path and type(row[4]) is bytes and 0<len(row[4])<=MIB
            and pin(row[4])==self.pins[path] and type(code) is types.CodeType and type(namespace) is dict)
        linecap=row[4].count(b"\n")+int(not row[4].endswith(b"\n"))
        need(0<linecap<=32768)
        seen={};stack=[code];extent=0
        while stack:
            c=stack.pop();key=id(c)
            if key in seen:
                need(seen[key][0] is c)
                continue
            need(type(c) is types.CodeType and c.co_filename==str(row[0]) and key not in self.codes
                and len(seen)<4096)
            extent+=len(c.co_code);need(extent<=4*MIB)
            allowed=set()
            for a,b,n in c.co_lines():
                need(type(a) is int and type(b) is int and 0<=a<=b<=len(c.co_code)
                    and (n is None or type(n) is int and 0<=n<=linecap))
                if b>a and n is not None and n>0:allowed.add(n)
            seen[key]=(c,namespace,path,frozenset(allowed))
            stack.extend(x for x in c.co_consts if type(x) is types.CodeType)
        # Keep strong code and globals references throughout the trace. ID is
        # only an index; exact object identity is always rejoined.
        self.roles[path]=(linecap,set());self.codes.update(seen)
    def observe(self,code,namespace,event,line):
        need(self.active and event in ("call","line","return","exception"))
        held=self.codes.get(id(code))
        if held is None:return False
        c,owner,path,allowed=held
        need(c is code and owner is namespace)
        if event=="line":
            need(type(line) is int and line in allowed and 1<=line<=self.roles[path][0])
            self.roles[path][1].add(line)
        return True
    def _trace(self,frame,event,arg):
        need(self.active and type(frame) is types.FrameType and threading.get_ident()==self.thread)
        if not self.observe(frame.f_code,frame.f_globals,event,frame.f_lineno):return None
        if event=="call":
            frame.f_trace_lines=True;frame.f_trace_opcodes=False
        return self.callback
    def same_thread(self):
        need(threading.get_ident()==self.thread and threading.current_thread() is self.owner
            and self.owner is threading.main_thread() and threading.enumerate()==[self.owner])
    def start(self):
        self.same_thread()
        need(not self.active and sys.gettrace() is None and sys.getprofile() is None)
        self.active=True;sys.settrace(self.callback);self.guard()
    def guard(self):
        self.same_thread();need(self.active and sys.gettrace() is self.callback and sys.getprofile() is None)
    def begin_test(self,tid,expected):
        self.guard()
        need(type(tid) is str and len(self.started)==len(self.stopped)<len(expected)
            and tid==expected[len(self.started)])
        self.started.append(tid)
    def end_test(self,tid):
        self.guard()
        need(len(self.started)==len(self.stopped)+1 and tid==self.started[-1])
        self.stopped.append(tid)
    def finish(self,expected):
        self.guard()
        need(self.started==self.stopped==expected and set(self.roles)==set(TRACE_ROLES))
        sys.settrace(None);need(sys.gettrace() is None and sys.getprofile() is None)
        self.active=False;self.same_thread()
        rows=[]
        for path in TRACE_ROLES:
            cap,hits=self.roles[path]
            ids=sorted(hits)
            need(all(type(n) is int and 1<=n<=cap for n in ids))
            rows.append({"path":path,"sourcePin4":self.pins[path],"physicalLineCap":cap,
                "observedLineIDs":ids})
        need(any(row["observedLineIDs"] for row in rows))
        return rows

def birth_trace_receipt(base,stage):
    global STICKY
    chain(base,stage);p=base/"trace-receipt.json"
    try:p.lstat()
    except FileNotFoundError:pass
    else:need(False)
    STICKY=True
    fd=os.open(p,os.O_RDWR|os.O_CREAT|os.O_EXCL|os.O_NOFOLLOW|os.O_NONBLOCK|os.O_CLOEXEC,0o400)
    stage=chain(base,stage,mutable=base);m=mark(os.fstat(fd))
    need(type(fd) is int and fd>=3 and stat.S_ISREG(m[2]) and stat.S_IMODE(m[2])==0o400
        and m[3]==1 and m[4]==os.geteuid() and m[6]==0 and named(p,stage)==m)
    need(os.pread(fd,1,0)==b"" and m==mark(os.fstat(fd))==named(p,stage))
    return [p,stage,m,fd]

def retire_trace_receipt(row,body):
    need(type(row) is list and len(row)==4 and (body is None or type(body) is bytes and 0<len(body)<=TRACE_CAP))
    p,parents,m,fd=row
    need(p.name=="trace-receipt.json" and type(fd) is int and fd>=3
        and m==named(p,parents)==mark(os.fstat(fd)) and m[6]==0 and m[3]==1
        and stat.S_ISREG(m[2]) and stat.S_IMODE(m[2])==0o400 and m[4]==os.geteuid())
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

def trace_receipt(head,run,image,profile,rows,stockpins,worktree):
    worktree_summary_valid(worktree)
    need(type(rows) is list and [row["path"] for row in rows]==list(TRACE_ROLES))
    need(image_profile("ubuntu26",image,profile)==(image,profile))
    need(type(stockpins) is dict and set(stockpins)=={"python","git"})
    for key,path in (("python",PY),("git",GIT)):
        w=stockpins[key];need(type(w) is list and len(w)==4 and w[:2]==list(STOCK[str(path)])
            and re.fullmatch(r"[a-f0-9]{40}",w[2]) and re.fullmatch(r"[a-f0-9]{64}",w[3]))
    r={"schema":"flitz-hosted-python-positive-line-events-v3","repo":REPO,"head":head,
        "parent":EXPECTED_PARENT,"run":{"id":run,"attempt":1,"job":"conditional-dev-owner-pure59"},
        "image":image,"imageProfile":profile,"runtime":"CPython-3.14.4-isolated-no-site-no-bytecode","toolPin4":stockpins,
        "toolPins":{"python":list(STOCK[str(PY)]),"git":list(STOCK[str(GIT)])},
        "sourceRoles":9,"maintainedRoles":5,"originalMethods":48,"originalControls":59,
        "configureAccepted":2,"configureRefused":9,"hostMethods":16,"traceOwnerMethods":len(TRACE_IDS),
        "testIDs":IDS+HOST_IDS+TRACE_IDS,"worktreeConfig":worktree,"auditDenials":0,"sourceAndStockKnownClosed":True,
        "originalCodeAndModuleGlobalsIdentity":True,"singleMainThreadObserved":True,
        "measurement":"positive-observed-CPython-line-events-only","lineEvents":rows,
        "staticStatementJoin":False,"branchOrFunctionMeasurement":False,"providerUpload":False,
        "artifactClosureRequiresNaturalProducerSuccess":True,"wholeProject":False}
    b=json.dumps(r,sort_keys=True,separators=(",",":"),ensure_ascii=True,allow_nan=False).encode("ascii")+b"\n"
    need(0<len(b)<=TRACE_CAP)
    return b

def execute(roles,trace):
    global PHASE
    PHASE="pure-controls"
    # This is a Python audit tripwire, not a kernel sandbox or the cloud protected bwrap proof.
    denied=[]
    def audit(event,args):
        if event.startswith(("socket.","subprocess.","ctypes.dl","os.exec","os.spawn","os.posix_spawn","os.fork","os.system")) or event in ("os.kill","os.killpg","os.mkdir","os.remove","os.rmdir","os.rename","os.chmod","os.chown","os.truncate","os.link","os.symlink"):
            denied.append(event);raise RuntimeError("pure-external-call-refused")
        if event=="open" and len(args)==3 and type(args[2]) is int and args[2]&(os.O_WRONLY|os.O_RDWR|os.O_CREAT|os.O_TRUNC|os.O_APPEND):
            denied.append("open-write");raise RuntimeError("pure-write-refused")
    sys.addaudithook(audit)
    trace.start()
    V=fixed_load(roles,Role.CONDITIONAL_DB,trace);T=fixed_load(roles,Role.CONDITIONAL_TEST)
    D=fixed_load(roles,Role.DEV_DB,trace);U=fixed_load(roles,Role.DEV_TEST)
    C=fixed_load(roles,Role.CONDITIONAL_CONFIG,trace);W=fixed_load(roles,Role.WRAPPER,trace);X=fixed_load(roles,Role.WRAPPER_TEST)
    H=fixed_load(roles,Role.HOST_TEST);trace.guard()
    suite=unittest.TestSuite([*unittest.defaultTestLoader.loadTestsFromTestCase(T.ConditionalObjectDb),
        *unittest.defaultTestLoader.loadTestsFromTestCase(U.DevObjectDB),
        *unittest.defaultTestLoader.loadTestsFromTestCase(X.Wire),*unittest.defaultTestLoader.loadTestsFromTestCase(X.Owner)])
    host_suite=unittest.defaultTestLoader.loadTestsFromTestCase(H.HostOwner)
    trace_suite=unittest.defaultTestLoader.loadTestsFromTestCase(H.TraceOwner)
    need([t.id() for t in suite]==IDS and len(set(IDS))==48)
    need([t.id() for t in host_suite]==HOST_IDS and len(set(HOST_IDS))==16)
    need([t.id() for t in trace_suite]==TRACE_IDS and len(set(TRACE_IDS))==10)
    expected=IDS+HOST_IDS+TRACE_IDS
    need(len(expected)==len(set(expected))==74)
    class CheckedResult(unittest.TextTestResult):
        def startTest(self,test):
            trace.begin_test(test.id(),expected)
            super().startTest(test)
            trace.guard()
        def stopTest(self,test):
            trace.guard()
            super().stopTest(test)
            trace.end_test(test.id())
    runner=unittest.TextTestRunner(stream=io.StringIO(),verbosity=0,resultclass=CheckedResult)
    result=runner.run(suite);trace.guard()
    host_result=runner.run(host_suite);trace.guard()
    trace_result=runner.run(trace_suite);trace.guard()
    config_ok=False
    try:C.target_configure_controls();config_ok=True
    except C.Hold:pass
    trace.guard();rows=trace.finish(expected)
    results=(result,host_result,trace_result)
    failed=[t.id() for r in results for t,_ in r.failures+r.errors]
    need(all(x in expected for x in failed))
    known=result.testsRun==48 and host_result.testsRun==16 and trace_result.testsRun==10 and config_ok and not denied
    known=known and all(not r.skipped and not r.expectedFailures and not r.unexpectedSuccesses for r in results)
    return (known and all(r.wasSuccessful() for r in results)),result.testsRun,host_result.testsRun,trace_result.testsRun,failed,len(denied),rows
def main(hostrow,hostpin,hostcode):
    global PHASE,STICKY
    PHASE="host-context"
    root,temp,head,run,image,profile=context(os.environ)
    need(type(hostrow) is list and len(hostrow)==5 and hostrow[0]==root/HOST_PATH
        and type(hostpin) is list and pin(hostrow[4])==hostpin and HOST_PATH not in PINS)
    rejoin(hostrow);proof_pins={**PINS,HOST_PATH:hostpin}
    need(type(hostcode) is types.CodeType and type(__loader__) is not type(None)
        and getattr(__loader__,"code",None) is hostcode and sys.modules.get(__name__).__dict__ is globals())
    trace=LineEvents(root,proof_pins);trace.admit(HOST_PATH,hostrow,hostcode,globals())
    PHASE="host-stock";root_rows=chain(root);temp_rows=chain(temp);need(temp_rows[-1][1][4]==os.geteuid());capacity(temp)
    event_path=temp/"_github_workflow"/"event.json";need(os.environ.get("GITHUB_EVENT_PATH")==str(event_path))
    eventrow=read_held(event_path,chain(event_path.parent,temp_rows),os.geteuid(),16*MIB)
    ev=canonical(eventrow[4]);need(ev["before"]==EXPECTED_PARENT and ev["after"]==head and ev["forced"] is False
        and ev["ref"]=="refs/heads/main" and ev["repository"]["private"] is False and ev["repository"]["full_name"]==REPO
        and type(ev["repository"]["id"]) is int and ev["repository"]["id"]==1449269445
        and type(ev["repository"]["owner"]["id"]) is int and ev["repository"]["owner"]["id"]==28989754
        and ev["sender"]["login"]=="strmt7" and type(ev["sender"]["id"]) is int and ev["sender"]["id"]==28989754)
    close(eventrow);rejoin(hostrow)
    PHASE="host-stock-python";py=stock(PY)
    PHASE="host-stock-git";git=stock(GIT)
    PHASE="git-source";git_rows,configrow,base,stage,wt=private_config(root,root_rows,temp,temp_rows,run,git)
    git_phase("git-head-index-held");worktree_rejoin(wt)
    headrow=read_held(root/".git"/"HEAD",git_rows,os.geteuid(),4096)
    indexrow=read_held(root/".git"/"index",git_rows,os.geteuid(),16*MIB)
    verify_native(root,head,git,git_rows,configrow,proof_pins,wt);rejoin(headrow);rejoin(indexrow);rejoin(hostrow)
    PHASE="held-source";roles={}
    for p,want in sorted(PINS.items()):
        path=root/p;parent=chain(path.parent,root_rows)
        original=named(path,parent)
        need(original[6]==want[0])
        row=read_held(path,parent,os.geteuid(),want[0],original)
        need(pin(row[4])==want);roles[p]=row
    need(len(roles)==8)
    # Complete current native/Git source proof and known direct child closure before audit forbids all further children.
    # Hold the exact original HEAD/index/config and stock marks through the pure test process; no Git child after audit.
    verify_native(root,head,git,git_rows,configrow,proof_pins,wt);rejoin(headrow);rejoin(indexrow);rejoin(hostrow)
    for kind,lim in ((resource.RLIMIT_AS,(2<<30,2<<30)),(resource.RLIMIT_FSIZE,(16<<20,16<<20)),(resource.RLIMIT_CPU,(60,60)),(resource.RLIMIT_CORE,(0,0))):resource.setrlimit(kind,lim)
    PHASE="trace-receipt-birth";out=birth_trace_receipt(base,stage)
    ok,count,host_count,trace_count,failed,denied,rows=execute(roles,trace)
    PHASE="final-rejoin"
    for p,row in reversed(tuple(roles.items())):
        rejoin(row);need(pin(row[4])==PINS[p]);close(row)
    chain(root,root_rows);chain(root/".git",git_rows)
    stockpins={"python":pin(py[4]),"git":pin(git[4])}
    git_phase("git-worktree-final");worktree=worktree_retire(wt)
    PHASE="final-rejoin"
    for row in (indexrow,headrow,configrow,git,py):close(row)
    rejoin(hostrow);need(pin(hostrow[4])==hostpin);close(hostrow)
    PHASE="trace-receipt-final"
    need(image_profile(os.environ.get("ImageOS"),os.environ.get("ImageVersion"),os.environ.get("FLITZ_CONDITIONAL_DEV_IMAGE_PROFILE"))==(image,profile))
    body=trace_receipt(head,run,image,profile,rows,stockpins,worktree) if ok else None
    extent=retire_trace_receipt(out,body);STICKY=False
    if not ok:
        need(extent==0)
        print("FS_CONDITIONAL_DEV_HOSTED_PURE HOLD methods="+str(count)+" hostMethods="+str(host_count)+" traceOwnerMethods="+str(trace_count)+" failedIDs="+",".join(failed)+" audit_denied="+str(denied)+" compiler=NO provider=NO successor=NO",flush=True)
        return HOLD
    need(body is not None and extent==len(body))
    print("FS_CONDITIONAL_DEV_HOSTED_PURE PASS methods="+str(count)+" configureAccepted=2 configureRefused=9 originalControls=59 hostMethods="+str(host_count)+" traceOwnerMethods="+str(trace_count)+" sourceRoles=9 observedLineIDs="+str(sum(len(row["observedLineIDs"]) for row in rows))+" traceReceiptBytes="+str(extent)+" traceReceiptSHA256="+hashlib.sha256(body).hexdigest()+" image="+image+" imageProfile="+profile+" worktreeConfig="+worktree["state"]+" audit_denied=0 cp=3.14.4 compiler=NO provider=NO native=NO bwrap=NO",flush=True)
    return 0
def entry(hostrow,hostpin,hostcode):
    global STICKY
    # The bootstrap has transferred one exact original held owner. No success before its close.
    STICKY=True
    try:return main(hostrow,hostpin,hostcode)
    except BaseException:
        if STICKY:unknown()
        print("FS_CONDITIONAL_DEV_HOSTED_PURE HOLD phase="+PHASE+" successor=NO",flush=True)
        return HOLD
