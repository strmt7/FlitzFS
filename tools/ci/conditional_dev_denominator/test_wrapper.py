"""Invented conditional/dev carrier wire and owner controls, no real I/O or child."""
import base64
import copy
import hashlib
import json
import signal
import stat
import subprocess
import unittest
from types import SimpleNamespace
from pathlib import Path
from unittest.mock import Mock, patch
import wrapper as w

HEAD="b"*40
PARENT="a"*40
TREE="c"*40
RUN="123"
IMAGE="20261220.41.1"
REG=stat.S_IFREG|0o400
UID=1001
def fake_mark(ino,size):
    return (3,ino,REG,1,UID,UID,size,7,8)
def plan(mode):
    kind,count,maint,profile,_=w.MODE_ROWS[mode]
    roles={f"src/header{n:02}.hpp":{"class":"maintained","lineCap":12} for n in range(maint)}
    variants=[]
    for n in range(count):
        tu=f"tests/test{n:02}.cpp";roles[tu]={"class":"test","lineCap":5}
        row={"target":f"test{n:02}","tu":tu,"lexical":[tu,"src/header00.hpp","src/header01.hpp","src/header02.hpp"]}
        if kind=="conditional":row["threads"]=mode=="block"
        variants.append(row)
    return {"schema":"flitz-FS-original-root-CMake-conditional-object-zero-plan-v2" if kind=="conditional" else
            "flitz-FS-original-dev-standalone-object-zero-plan-v1","repo":"strmt7/FlitzFS","mode":mode,
            "reviewHead":PARENT,"reviewTree":TREE,"stockProfile":profile,
            "scopeRows":{"legacy":48,"block":53,"clean-dev":31,"compat-read":37,"compat-migrate":37}[mode],
            "scopeTreePin4":w.pin(b"invented tree"),"scopeIndexPin4":w.pin(b"invented index"),
            "configureProfile":"invented explicitly distinct "+mode,"configureDefinitions":["INVENTED=ON"],
            "roles":roles,"variants":variants}
def child(raw=b""):
    return {"naturalRC":0,"groupClosed":True,"stdout":w.pin(raw),"stderr":w.pin(b""),
            "capacityBefore":{"disk":2*1024**3,"memKiB":4*1024**2,"load":0.0}}
def closure(profile):
    rows=[]
    for role,version in sorted(w.stock_versions(IMAGE).items()):
        v="cc" if role=="clang" else role
        rows.append({"role":role,"version":version,"binaryBytes":40+len(v),
                     "binarySHA256":hashlib.sha256(("invented "+v).encode()).hexdigest()})
    return {"schema":"flitz-hosted-native-stock-closure-v1","imageLabel":IMAGE,"toolchainProfile":profile,
            "roles":rows,"preflightComplete":True,"finalFullRejoin":True,"sourceRejoin":True,"knownChildrenClosed":True}
def receipt(p):
    mode=p["mode"];kind,count,maint,profile,_=w.MODE_ROWS[mode]
    rows=[]
    for v in p["variants"]:
        a={"id":v["target"],"tu":v["tu"],"threadsFlag":False,
           **{k:w.pin(("invented "+k).encode()) for k in ("actualArgvPin4","flagsPin4","includesPin4","objectPin4","dependencyPin4")},
           "actualDependencies":v["lexical"],"compile":child(),"export":child(b"invented normalized export pin"),
           "exportState":"COMPILER_SOURCE_RECORDS","rawRecordCount":2,"recordPaths":["src/header00.hpp","src/header01.hpp"],
           "mappedMaintained":[{"path":"src/header00.hpp","lines":[1,2]},{"path":"src/header01.hpp","lines":[5]}],
           "branchFunctionIdentity":"VARIANT_ONLY_NOT_MERGED_OR_UPLOADED"}
        rows.append(a)
    maintained=[]
    for path in sorted(q for q,r in p["roles"].items() if r["class"]=="maintained"):
        lines=[1,2] if path=="src/header00.hpp" else [5] if path=="src/header01.hpp" else []
        state="MAPPED_ZERO_BASELINE" if lines else "COMPILED_NO_EXECUTABLE_MAPPING_OBSERVED" if path=="src/header02.hpp" else "UNRESOLVED"
        maintained.append({"path":path,"lines":lines,"state":state})
    doc={"schema":"flitz-FS-conditional-original-CMake-object-zero-actual-v2" if kind=="conditional" else
         "flitz-FS-original-dev-standalone-CMake-object-zero-actual-v1","repo":"strmt7/FlitzFS","head":HEAD,"parent":PARENT,"tree":TREE,
         "runID":RUN,"runAttempt":1,"mode":mode,"stockClosure":closure(profile),
         "configureProfile":p["configureProfile"],"configureDefinitions":p["configureDefinitions"],
         "scopeTreePin4":p["scopeTreePin4"],"scopeIndexPin4":p["scopeIndexPin4"],"sourceReviewHead":PARENT,
         "configure":child(b"invented configure"),"compileDatabasePin4":w.pin(b"invented DB"),
         "compileDatabaseRows":count,"objects":rows,"maintained":maintained,"mappedFiles":2,"mappedLines":3,
         "objectOnly":True,"noFirstPartyTargetLink":True,"cmakeInternalProbeCompileLinkPossible":True,
         "noRuntime":True,"noProviderUpload":True,"noFabricatedZero":True,"optionalPython3FindDisabled":kind=="conditional"}
    if kind=="conditional":doc["ordinaryConfigureEquivalent"]=False
    else:doc.update(ordinaryRootConfigureEquivalent=False,originalStandaloneConfigurePreserved=True,
        compatNativeBuildTestsForcedOff=mode!="clean-dev",configuredSourceRoot="clean_product" if mode=="clean-dev" else "tools/dev/compatibility")
    return doc
def parse(p,d):
    return w.receipt_summary(w.wire(d),p,p["mode"],HEAD,PARENT,RUN,IMAGE)

class Wire(unittest.TestCase):
    def test_inert_event_before_io(self):
        with patch.object(w,"chain",side_effect=AssertionError("metadata")) as chain,patch.object(w,"inflate",side_effect=AssertionError("inflate")) as inflate,patch.object(w.subprocess,"Popen",side_effect=AssertionError("child")) as child:
            with self.assertRaises(ValueError):w.main()
            chain.assert_not_called();inflate.assert_not_called();child.assert_not_called()
    def test_all_five_distinct_plan_shapes_and_pins(self):
        for mode in w.MODE_ROWS:
            p=plan(mode);raw=w.wire(p)
            with patch.object(w,"EXPECTED_PARENT",PARENT),patch.object(w,"PLAN_PINS",{mode:w.pin(raw)}):
                self.assertEqual(w.mode_plan(raw,mode),p)
                with self.assertRaises(ValueError):w.mode_plan(raw+b" ",mode)
            for k,value in (("schema","wrong"),("reviewHead","d"*40),("stockProfile","wrong"),
                            ("scopeRows",1),("reviewTree","g"*40)):
                q=dict(p,**{k:value});body=w.wire(q)
                with patch.object(w,"EXPECTED_PARENT",PARENT),patch.object(w,"PLAN_PINS",{mode:w.pin(body)}):
                    with self.assertRaises(ValueError):w.mode_plan(body,mode)
            q=copy.deepcopy(p);q["variants"][0]["threads"]=False if mode=="block" else True
            body=w.wire(q)
            with patch.object(w,"EXPECTED_PARENT",PARENT),patch.object(w,"PLAN_PINS",{mode:w.pin(body)}):
                with self.assertRaises(ValueError):w.mode_plan(body,mode)
    def test_pre_mutation_held_event_unknown_never_downgrades(self):
        root=Path("/private/work/FlitzFS/FlitzFS");base=Path("/private/work/_temp")
        env={"GITHUB_EVENT_PATH":str(base/"_github_workflow"/"event.json")}
        with patch.object(w,"active",False),patch.object(w.os,"environ",env),patch.object(w,"event_authority",return_value=(root,base,HEAD,RUN,"legacy",IMAGE)),patch.object(w,"base_owner",return_value=()),patch.object(w,"chain",return_value=()),patch.object(w,"held_read",side_effect=SystemExit(79)) as read,patch.object(w,"inflate",side_effect=AssertionError("unadmitted")) as inflate,patch.object(w.os,"_exit",side_effect=SystemExit(79)) as exit_,patch("builtins.print") as printed:
            with self.assertRaises(SystemExit) as exc:w.entry()
            self.assertEqual(exc.exception.code,79);exit_.assert_called_once_with(79)
            printed.assert_called_once_with("FS_CONDITIONAL_DEV_CARRIER_UNKNOWN phase=preflight-custody successor=NO",flush=True)
            read.assert_called_once_with(base/"_github_workflow"/"event.json",(),16*w.MIB);inflate.assert_not_called()
        with patch.object(w,"active",False),patch.object(w,"main",side_effect=ValueError("known refusal")),patch.object(w.os,"_exit",side_effect=AssertionError("not unknown")) as exit_,patch("builtins.print") as printed:
            self.assertEqual(w.entry(),78);exit_.assert_not_called()
            printed.assert_called_once_with("FS_CONDITIONAL_DEV_CARRIER_HOLD phase=preflight successor=NO",flush=True)
    def test_original_thread_permission_not_forced_emitted_flag(self):
        for mode in w.MODE_ROWS:
            p=plan(mode);d=receipt(p);self.assertEqual(parse(p,d)[:2],(2,3))
            q=copy.deepcopy(d);q["objects"][0]["threadsFlag"]=True
            if mode=="block":self.assertEqual(parse(p,q)[:2],(2,3))
            else:
                with self.assertRaises(ValueError):parse(p,q)
            q=copy.deepcopy(d);q["objects"][0]["threadsFlag"]=1
            with self.assertRaises(ValueError):parse(p,q)
    def test_exact_bounded_zlib_and_eof(self):
        body=b"invented exact source";good=zlib_data(body)
        with patch.object(w,"PART_LENGTHS",{"key":[len(good)]}):
            self.assertEqual(w.inflate([good],w.pin(body),"key"),body)
            for bad in ([good+"A"],[good[:-1]],["%"*len(good)],[True]):
                with self.assertRaises((ValueError,TypeError)):w.inflate(bad,w.pin(body),"key")
        trailing=base64.b64encode(base64.b64decode(good)+b"x").decode("ascii")
        with patch.object(w,"PART_LENGTHS",{"key":[len(trailing)]}):
            with self.assertRaises(ValueError):w.inflate([trailing],w.pin(body),"key")
        with patch.object(w,"PART_LENGTHS",{"key":[len(good)]}):
            with self.assertRaises(ValueError):w.inflate([good],w.pin(body+b"x"),"key")
    def test_all_five_receipts_exact_union_no_double_count(self):
        for mode in w.MODE_ROWS:
            p=plan(mode);d=receipt(p)
            files,lines,rows=parse(p,d)
            self.assertEqual((files,lines,len(rows)),(2,3,len(p["variants"])))
            self.assertTrue(all(x[1:]==(4,2) for x in rows))
            marker=w.pass_lines(mode,(files,lines,rows),w.pin(w.wire(d))[1],IMAGE).decode().splitlines()
            self.assertEqual(len(marker),8+len(rows)+1)
            self.assertIn("mapped=2 lines=3 hits=0 targetLink=NO runtime=NO provider=NO",marker[-1])
    def test_known_no_records_explicit_no_fake_zero(self):
        p=plan("clean-dev");d=receipt(p)
        d["objects"][0].update(export=child(),exportState="NO_COMPILER_SOURCE_RECORDS",rawRecordCount=0,recordPaths=[],mappedMaintained=[])
        d["mappedFiles"]=d["mappedLines"]=0
        for row in d["maintained"]:
            row["lines"]=[];row["state"]="COMPILED_NO_EXECUTABLE_MAPPING_OBSERVED" if row["path"] in p["variants"][0]["lexical"] else "UNRESOLVED"
        self.assertEqual(parse(p,d)[:2],(0,0))
        for mutate in (lambda x:x["maintained"][0].update(lines=[1],state="MAPPED_ZERO_BASELINE"),
                       lambda x:x["objects"][0].update(export=child(b"unexpected nonempty")),
                       lambda x:x["objects"][0].update(rawRecordCount=1)):
            q=copy.deepcopy(d);mutate(q)
            with self.assertRaises(ValueError):parse(p,q)
    def test_line_and_roster_refusals(self):
        p=plan("legacy");d=receipt(p)
        actions=(lambda x:x.update(mappedLines=4),
                 lambda x:x["maintained"][0].update(lines=[1,3]),
                 lambda x:x["maintained"][2].update(state="UNRESOLVED"),
                 lambda x:x["objects"][0]["mappedMaintained"][0].update(lines=[1,1]),
                 lambda x:x["objects"][0]["mappedMaintained"][0].update(lines=[13]),
                 lambda x:x["objects"][0]["mappedMaintained"][0].update(lines=[True]),
                 lambda x:x["objects"][0]["actualDependencies"].append("src/foreign.hpp"),
                 lambda x:x["objects"][0]["recordPaths"].append("src/header02.hpp"),
                 lambda x:x["objects"][0].update(actualDependencies=[a for a in x["objects"][0]["actualDependencies"] if a!="src/header01.hpp"]),
                  lambda x:x["objects"][0].update(actualDependencies=x["objects"][0]["actualDependencies"][1:]),
                 lambda x:x["objects"][0].update(branchFunctionIdentity="GLOBAL"))
        for mutate in actions:
            q=copy.deepcopy(d);mutate(q)
            with self.assertRaises(ValueError):parse(p,q)
        q=copy.deepcopy(d)
        # A conservative source quote closure is not an exact dependency list.
        # Header02 remains compiled by other variants and has no compiler record.
        q["objects"][0]["actualDependencies"].remove("src/header02.hpp")
        files,lines,rows=parse(p,q)
        self.assertEqual((files,lines,rows[0]),(2,3,(p["variants"][0]["target"],3,2)))
    def test_receipt_identity_exact_schema_no_payload_or_policy(self):
        p=plan("compat-read");d=receipt(p)
        actions=(lambda x:x.update(extraOpaque="not admitted"),lambda x:x["objects"][0].update(extra="not admitted"),
                 lambda x:x.update(head="d"*40),lambda x:x.update(parent="d"*40),
                 lambda x:x.update(runAttempt=True),lambda x:x.update(sourceReviewHead="d"*40),
                 lambda x:x.update(noProviderUpload=False),lambda x:x.update(noFirstPartyTargetLink=False),
                 lambda x:x.update(noRuntime=False),lambda x:x.update(ordinaryRootConfigureEquivalent=True),
                 lambda x:x.update(compatNativeBuildTestsForcedOff=False),
                 lambda x:x.update(configureProfile="ordinary"),
                 lambda x:x.update(compileDatabaseRows=True))
        for mutate in actions:
            q=copy.deepcopy(d);mutate(q)
            with self.assertRaises(ValueError):parse(p,q)
        raw=w.wire(d)
        for bad in (b" "+raw,raw.replace(b'"runAttempt":1',b'"runAttempt":1,"runAttempt":1'),raw.replace(b'"runAttempt":1',b'"runAttempt":NaN')):
            with self.assertRaises(ValueError):w.receipt_summary(bad,p,p["mode"],HEAD,PARENT,RUN,IMAGE)
    def test_exact_stock_profile_identity_and_children(self):
        p=plan("block");d=receipt(p)
        actions=(lambda x:x["stockClosure"].update(toolchainProfile="linux-clean-portable-r0"),
                 lambda x:x["stockClosure"].update(imageLabel="20261214.36.1"),
                 lambda x:x["stockClosure"].update(preflightComplete=1),
                 lambda x:x["stockClosure"]["roles"].reverse(),
                 lambda x:x["stockClosure"]["roles"][0].update(binaryBytes=True),
                 lambda x:x["stockClosure"]["roles"][1].update(binarySHA256="f"*64),
                 lambda x:x["stockClosure"]["roles"][0].update(binarySHA256="0"*64),
                 lambda x:x["configure"].update(naturalRC=False),
                 lambda x:x["configure"].update(groupClosed=False),
                 lambda x:x["configure"]["capacityBefore"].update(load=0),
                 lambda x:x["configure"]["capacityBefore"].update(load=8.1),
                 lambda x:x["objects"][0]["compile"].update(stdout=w.pin(b"unexpected")),
                 lambda x:x["objects"][0]["export"].update(stderr=w.pin(b"unexpected")))
        for mutate in actions:
            q=copy.deepcopy(d);mutate(q)
            with self.assertRaises(ValueError):parse(p,q)
    def test_hold_finite_terminal_marker_only(self):
        for mode in ("legacy","clean-dev"):
            kind=w.MODE_ROWS[mode][0];prefix=w.marker_prefix(kind)
            good=(prefix+"_HOLD phase=git-scope category=Hold reason=scope-tree\n").encode()
            self.assertEqual(w.hold_summary(b"invented private preceding line\n"+good,mode),("git-scope","Hold","scope-tree"))
            for bad in (good[:-1],good.replace(b"scope-tree",b"unknown-private-text"),
                        good.replace(b"category=Hold",b"category=OtherValue"),good+b"invented trailing\n"):
                self.assertIsNone(w.hold_summary(bad,mode))
    def test_exact_event_role_and_no_credential_names(self):
        env={"CI":"true","GITHUB_ACTIONS":"true","RUNNER_ENVIRONMENT":"github-hosted","RUNNER_OS":"Linux","RUNNER_ARCH":"X64",
             "GITHUB_REPOSITORY":"strmt7/FlitzFS","GITHUB_REPOSITORY_ID":"1449269445","GITHUB_REPOSITORY_OWNER_ID":"28989754",
             "GITHUB_REF":"refs/heads/main","GITHUB_EVENT_NAME":"push","GITHUB_RUN_ATTEMPT":"1","GITHUB_ACTOR":"strmt7",
             "GITHUB_TRIGGERING_ACTOR":"strmt7","GITHUB_JOB":"baseline","FLITZ_PUBLIC":"public","FLITZ_PUSH_BEFORE":PARENT,
             "FLITZ_PUSH_FORCED":"false","GITHUB_SHA":HEAD,"GITHUB_RUN_ID":RUN,"FLITZ_CONDITIONAL_MODE":"legacy",
             "GITHUB_WORKFLOW_SHA":HEAD,"FLITZ_PUSH_AFTER":HEAD,"RUNNER_TRACKING_ID":"github_01234567-0123-4567-89ab-0123456789ab",
             "ImageVersion":IMAGE,"GITHUB_WORKSPACE":"/private/work/FlitzFS/FlitzFS","RUNNER_TEMP":"/private/work/_temp"}
        with patch.object(w,"EXPECTED_PARENT",PARENT),patch.object(w.sys,"version_info",(3,14,4)),patch.object(w.sys,"flags",SimpleNamespace(isolated=1,no_site=1,dont_write_bytecode=1,optimize=0)):
            self.assertEqual(w.event_authority(env),(Path(env["GITHUB_WORKSPACE"]),Path(env["RUNNER_TEMP"]),HEAD,RUN,"legacy",IMAGE))
            for key,val in (("GITHUB_REPOSITORY_ID","other"),("GITHUB_JOB","other"),("FLITZ_PUSH_FORCED","true"),
                            ("FLITZ_PUSH_BEFORE","c"*40),("RUNNER_TEMP","/foreign/_temp"),("GITHUB_RUN_ATTEMPT","2"),
                            ("ACTIONS_ID_TOKEN_REQUEST_TOKEN",""),("GH_TOKEN","invented")):
                with self.assertRaises(ValueError):w.event_authority(dict(env,**{key:val}))
    def test_original_ancestor_root_first_before_deeper_contact(self):
        names=[Path("/"),Path("/private"),Path("/private/stage")]
        marks=[(3,n,stat.S_IFDIR|0o700,2,UID,UID,0,7,8) for n in range(1,4)]
        expected=tuple(zip(names,marks))
        with patch.object(w.Path,"lstat",autospec=True,side_effect=lambda p:dict(expected)[p]) as named,patch.object(w,"mark",side_effect=lambda x:x),patch.object(w.os,"geteuid",return_value=UID):
            self.assertEqual(w.chain(names[-1],expected),expected)
            self.assertEqual([x.args[0] for x in named.call_args_list],names)
        changed=dict(expected);changed[names[1]]=(3,99,*marks[1][2:])
        with patch.object(w.Path,"lstat",autospec=True,side_effect=lambda p:changed[p]) as named,patch.object(w,"mark",side_effect=lambda x:x),patch.object(w.os,"geteuid",return_value=UID):
            with self.assertRaises(ValueError):w.chain(names[-1],expected)
            self.assertEqual([x.args[0] for x in named.call_args_list],names[:2])
    def test_held_reader_preopen_refusal_and_sticky_unknown_after_open(self):
        path=Path("/invented");m=fake_mark(9,4);fifo=(3,9,stat.S_IFIFO|0o400,1,UID,UID,4,7,8)
        with patch.object(w,"named",return_value=fifo),patch.object(w.os,"geteuid",return_value=UID),patch.object(w.os,"open",side_effect=AssertionError("open")) as opened:
            with self.assertRaises(ValueError):w.held_read(path,(),8)
            opened.assert_not_called()
        with patch.object(w,"named",return_value=m),patch.object(w.os,"geteuid",return_value=UID),patch.object(w.os,"open",return_value=17) as opened,patch.object(w,"safe_read",side_effect=ValueError("invented mismatch")),patch.object(w.os,"close") as closed:
            with self.assertRaises(SystemExit) as exc:w.held_read(path,(),8)
            self.assertEqual(exc.exception.code,79);closed.assert_called_once_with(17)
            self.assertEqual(opened.call_args.args[1],w.os.O_RDONLY|w.os.O_NOFOLLOW|w.os.O_NONBLOCK|w.os.O_CLOEXEC)
    def test_source_pin_and_extent_before_capture_body(self):
        path=Path("/invented");m=fake_mark(9,4)
        with patch.object(w,"named",return_value=fake_mark(8,4)),patch.object(w.os,"fstat",return_value=m),patch.object(w,"mark",side_effect=lambda x:x),patch.object(w.os,"pread",side_effect=AssertionError("body")) as read:
            with self.assertRaises(ValueError):w.safe_read(path,17,m,(),8)
            read.assert_not_called()
        def pread(fd,n,offset):return b"data"[offset:offset+n]
        with patch.object(w,"named",return_value=m),patch.object(w.os,"fstat",return_value=m),patch.object(w,"mark",side_effect=lambda x:x),patch.object(w.os,"pread",side_effect=pread) as read:
            self.assertEqual(w.safe_read(path,17,m,(),8),b"data");self.assertEqual(read.call_count,3)

def zlib_data(body):
    import zlib
    return base64.b64encode(zlib.compress(body,9)).decode("ascii")

class Owner(unittest.TestCase):
    def exercise(self,rc,group,timeout=False,owned=True):
        base=Path("/private");stage=base/"owned"
        source=((stage/"actor.py",10,fake_mark(1,5),b"actor"),(stage/"public-plan.json",11,fake_mark(2,4),b"plan"))
        caps=((stage/"stdout",12,fake_mark(3,0),None),(stage/"stderr",13,fake_mark(4,0),None))
        allrows=source+caps;marks={r[1]:r[2] for r in allrows};names={r[0]:r[2] for r in allrows}
        perfd={10:b"actor",11:b"plan",12:b"",13:b""}
        proc=Mock();proc.pid=99
        if timeout:proc.wait.side_effect=[subprocess.TimeoutExpired("invented",1),0]
        else:proc.wait.return_value=rc
        proc.poll.return_value=None
        with patch.object(w,"owned_dir",return_value=()),patch.object(w,"safe_read",side_effect=lambda p,f,*a:perfd[f]) as read,patch.object(w,"named",side_effect=lambda p,*a:names[p]),patch.object(w,"capacity"),patch.object(w.os,"fstat",side_effect=lambda f:marks[f]),patch.object(w,"mark",side_effect=lambda x:x),patch.object(w.subprocess,"Popen",return_value=proc) as popen,patch.object(w.os,"killpg",side_effect=group) as kill,patch.object(w.os,"getpgid",return_value=99 if owned else 100),patch.object(w.os,"close") as close:
            result=None;error=None
            try:result=w.child_run(["invented"],base,{},source,caps,base,(),fake_mark(9,0),1)
            except (SystemExit,ValueError,OSError) as e:error=e
            return result,error,proc,popen,kill,close,read
    def test_natural_known_group_closed_source_and_capture_one_use(self):
        def absent(*args):raise ProcessLookupError
        for rc in (0,78):
            result,error,p,spawn,kill,close,read=self.exercise(rc,absent)
            self.assertIsNone(error);self.assertEqual(result,(rc,b"",b""))
            kill.assert_called_once_with(99,0);p.poll.assert_not_called()
            self.assertEqual([x.args[0] for x in close.call_args_list],[12,13,11,10]);self.assertEqual(read.call_count,6)
            self.assertTrue(spawn.call_args.kwargs["start_new_session"])
    def test_terminal_untyped_or_79_never_repoll_or_capture(self):
        for rc in (79,True,-1,None,1,256):
            result,error,p,spawn,kill,close,read=self.exercise(rc,None)
            self.assertIsNone(result);self.assertIsInstance(error,ValueError)
            p.poll.assert_not_called();kill.assert_not_called();close.assert_not_called();self.assertEqual(read.call_count,2)
    def test_terminal_live_or_ambiguous_group_no_successor(self):
        for group in (None,PermissionError):
            result,error,p,spawn,kill,close,read=self.exercise(0,group)
            self.assertIsNone(result)
            # Live group gives direct SystemExit(79). PermissionError unwinds to the active outer owner.
            if group is None:self.assertIsInstance(error,SystemExit);self.assertEqual(error.code,79)
            else:self.assertIsInstance(error,PermissionError)
            p.poll.assert_not_called();close.assert_not_called();self.assertEqual(read.call_count,2)
    def test_timeout_only_positive_original_group_signal_then_unknown(self):
        for owned in (True,False):
            result,error,p,spawn,kill,close,read=self.exercise(0,None,timeout=True,owned=owned)
            self.assertIsNone(result);self.assertIsInstance(error,SystemExit);self.assertEqual(error.code,79)
            p.poll.assert_called_once();close.assert_not_called();self.assertEqual(read.call_count,2)
            if owned:kill.assert_called_once_with(99,signal.SIGTERM)
            else:kill.assert_not_called()

if __name__=="__main__":
    unittest.main()
