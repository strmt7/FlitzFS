"""Exact invented hosted pure-owner custody tests; no real subprocess, stock, Git or source body contact.""" 
import stat
import types
import unittest
from pathlib import Path
from unittest import mock

import host_neutral as host


class HostOwner(unittest.TestCase):
    def marker(self, fd, size):
        return (3, fd, stat.S_IFREG | 0o600, 0, host.os.geteuid(), host.os.getegid(), size, 1, 1)

    def test_capture_second_extent_rejected_before_first_body(self):
        old = [self.marker(7, 0), self.marker(8, 0)]
        terminal = [self.marker(7, 1), self.marker(8, 65537)]
        with mock.patch.object(host.os, "fstat", side_effect=terminal), \
                mock.patch.object(host, "mark", side_effect=lambda value: value), \
                mock.patch.object(host.os, "pread") as body:
            with self.assertRaises(ValueError):
                host.capture_pair(7, 8, 1024, old)
            body.assert_not_called()

    def test_capture_both_pre_admitted_repeat_eof_and_close(self):
        old = [self.marker(7, 0), self.marker(8, 0)]
        final = {7: self.marker(7, 2), 8: self.marker(8, 1)}
        bodies = {7: b"ok", 8: b"e"}
        actions = []
        closed = set()
        def fstat(fd):
            actions.append(("mark", fd))
            if fd in closed:
                raise OSError(9, "invented closed")
            return final[fd]
        def pread(fd, count, off):
            actions.append(("body", fd))
            return bodies[fd][off:off+count]
        def close(fd):
            actions.append(("close", fd))
            closed.add(fd)
        with mock.patch.object(host.os, "fstat", side_effect=fstat), \
                mock.patch.object(host.os, "pread", side_effect=pread), \
                mock.patch.object(host.os, "close", side_effect=close), \
                mock.patch.object(host, "mark", side_effect=lambda value: value):
            self.assertEqual(host.capture_pair(7, 8, 1024, old), [b"ok", b"e"])
        self.assertEqual(actions[:2], [("mark", 7), ("mark", 8)])
        self.assertEqual(closed, {7, 8})
        self.assertEqual(actions.count(("close", 7)), 1)
        self.assertEqual(actions.count(("close", 8)), 1)

    def test_capture_original_identity_drift_refuses_before_body(self):
        old = [self.marker(7, 0), self.marker(8, 0)]
        terminal = [self.marker(7, 1), self.marker(99, 1)]
        with mock.patch.object(host.os, "fstat", side_effect=terminal), \
                mock.patch.object(host, "mark", side_effect=lambda value: value), \
                mock.patch.object(host.os, "pread") as body:
            with self.assertRaises(ValueError):
                host.capture_pair(7, 8, 1024, old)
            body.assert_not_called()

    def test_terminal_reserved_untyped_and_live_never_repoll_or_body(self):
        old = [self.marker(7, 0), self.marker(8, 0)]
        for rc, live in ((False, False), (-1, False), (79, False), (0, True)):
            with self.subTest(rc=rc, live=live):
                proc = mock.Mock(pid=44)
                proc.wait.return_value = rc
                group = mock.Mock(return_value=None) if live else mock.Mock(side_effect=ProcessLookupError)
                with mock.patch.object(host, "STICKY", False), \
                        mock.patch.object(host, "rejoin"), \
                        mock.patch.object(host.os, "memfd_create", side_effect=(7, 8)), \
                        mock.patch.object(host.os, "fstat", side_effect=old), \
                        mock.patch.object(host, "mark", side_effect=lambda value: value), \
                        mock.patch.object(host.subprocess, "Popen", return_value=proc), \
                        mock.patch.object(host.os, "killpg", group), \
                        mock.patch.object(host, "capture_pair") as capture, \
                        mock.patch.object(host, "unknown", side_effect=SystemExit(79)):
                    with self.assertRaises(SystemExit) as caught:
                        host.direct_git(["--git-dir=/invented/FlitzFS/FlitzFS/.git", "--work-tree=/invented/FlitzFS/FlitzFS", "--literal-pathspecs", "rev-parse", "--verify", "HEAD"], Path("/invented/FlitzFS/FlitzFS"), object())
                    self.assertEqual(caught.exception.code, 79)
                    capture.assert_not_called()
                    proc.poll.assert_not_called()
                    self.assertEqual(group.call_count, int(live))

    def test_preterminal_only_positive_owned_cleanup(self):
        old = [self.marker(7, 0), self.marker(8, 0)]
        for owned in (True, False):
            with self.subTest(owned=owned):
                proc = mock.Mock(pid=44)
                proc.wait.side_effect = [host.subprocess.TimeoutExpired("invented", 25), 0]
                proc.poll.return_value = None
                with mock.patch.object(host, "STICKY", False), \
                        mock.patch.object(host, "rejoin"), \
                        mock.patch.object(host.os, "memfd_create", side_effect=(7, 8)), \
                        mock.patch.object(host.os, "fstat", side_effect=old), \
                        mock.patch.object(host, "mark", side_effect=lambda value: value), \
                        mock.patch.object(host.subprocess, "Popen", return_value=proc), \
                        mock.patch.object(host.os, "getpgid", return_value=44 if owned else 77), \
                        mock.patch.object(host.os, "killpg") as signal, \
                        mock.patch.object(host, "capture_pair") as capture, \
                        mock.patch.object(host, "unknown", side_effect=SystemExit(79)):
                    with self.assertRaises(SystemExit):
                        host.direct_git(["--git-dir=/invented/FlitzFS/FlitzFS/.git", "--work-tree=/invented/FlitzFS/FlitzFS", "--literal-pathspecs", "rev-parse", "--verify", "HEAD"], Path("/invented/FlitzFS/FlitzFS"), object())
                    capture.assert_not_called()
                    proc.poll.assert_called_once_with()
                    if owned:
                        signal.assert_called_once_with(44, host.signal.SIGTERM)
                        self.assertEqual(proc.wait.call_args_list, [mock.call(timeout=25), mock.call(timeout=5)])
                    else:
                        signal.assert_not_called()

    def test_fixed_loader_one_use_code_identity_no_data_fallback(self):
        role = host.Role.CONDITIONAL_DB
        name, path = role.value
        body = b"VALUE = 7\n"
        row = [Path("/invented")/path, (), (), 99, body]
        with mock.patch.dict(host.PINS, {path: host.pin(body)}), \
                mock.patch.object(host, "rejoin") as join:
            loader = host.FixedHeldLoader(role, row)
            with self.assertRaises(ValueError):
                loader.get_code("not_an_admitted_literal")
            join.assert_not_called()
            code = loader.get_code(name)
            self.assertIs(type(code), types.CodeType)
            self.assertEqual(code.co_filename, str(row[0]))
            self.assertEqual(join.call_count, 2)
            with self.assertRaises(ValueError):
                loader.get_code(name)
            with self.assertRaises(ValueError):
                loader.get_data(str(row[0]))
            self.assertEqual(join.call_count, 2)

    def test_loader_role_and_existing_module_collision_refused_prebody(self):
        role = host.Role.CONDITIONAL_DB
        with mock.patch.object(host, "rejoin") as join:
            with self.assertRaises(ValueError):
                host.fixed_load({}, "conditional_object_db")
            with self.assertRaises(ValueError):
                host.fixed_load({p: None for p in host.PINS}, role)
            join.assert_not_called()

    def test_unbound_host_context_refuses_before_paths(self):
        with mock.patch.object(host, "EXPECTED_PARENT", "UNBOUND_CONDITIONAL_DEV_PURE59_PARENT"), \
                mock.patch.object(host.Path, "cwd") as cwd:
            with self.assertRaises(ValueError):
                host.context({})
            cwd.assert_not_called()
        # Exact source-bound parent, not a mock replacement of the host
        # EXPECTED_PARENT constant. All paths and runtime facts are invented
        # and admitted without touching any stock/source/event body.
        root=Path("/invented/FlitzFS/FlitzFS");temp=Path("/invented/_temp")
        parent=host.EXPECTED_PARENT;head="e"*40;run="123"
        self.assertNotEqual(parent,"ba04210d036767adba0d6d4c6b94a3a46366259c")
        self.assertNotEqual(parent,head)
        flags=types.SimpleNamespace(isolated=1,no_site=1,dont_write_bytecode=1,optimize=0)
        runtime=types.SimpleNamespace(executable=str(host.PY),version_info=(3,14,4),flags=flags)
        for image,profile in (("20261214.36.1","ubuntu26-cp3144-git-36.1"),("20261220.41.1","ubuntu26-cp3144-git-41.1")):
            env={"ImageOS":"ubuntu26","ImageVersion":image,"FLITZ_CONDITIONAL_DEV_IMAGE_PROFILE":profile,
                 "CI":"true","GITHUB_ACTIONS":"true","RUNNER_ENVIRONMENT":"github-hosted",
                 "RUNNER_OS":"Linux","RUNNER_ARCH":"X64","GITHUB_REPOSITORY":host.REPO,
                 "GITHUB_REPOSITORY_ID":"1449269445","GITHUB_REPOSITORY_OWNER_ID":"28989754",
                 "GITHUB_EVENT_NAME":"push","GITHUB_REF":"refs/heads/main","GITHUB_RUN_ATTEMPT":"1",
                 "GITHUB_ACTOR":"strmt7","GITHUB_TRIGGERING_ACTOR":"strmt7","GITHUB_JOB":"conditional-dev-owner-pure59",
                 "FLITZ_PUSH_BEFORE":parent,"FLITZ_PUSH_AFTER":head,"FLITZ_PUSH_FORCED":"false",
                 "GITHUB_SHA":head,"GITHUB_WORKFLOW_SHA":head,"GITHUB_RUN_ID":run,
                 "GITHUB_WORKSPACE":str(root),"RUNNER_TEMP":str(temp)}
            with (mock.patch.object(host,"sys",runtime),
                  mock.patch.object(host.os,"getuid",return_value=1001),mock.patch.object(host.os,"geteuid",return_value=1001),
                  mock.patch.object(host.Path,"cwd",return_value=root) as cwd,
                  mock.patch.object(host,"chain",side_effect=AssertionError("no named I/O")) as chain,
                  mock.patch.object(host,"stock",side_effect=AssertionError("no stock I/O")) as stock,
                  mock.patch.object(host,"read_held",side_effect=AssertionError("no body I/O")) as body):
                self.assertEqual(host.context(env),(root,temp,head,run,image,profile))
                cwd.assert_called_once_with();cwd.reset_mock()
                with self.assertRaises(ValueError):
                    host.context(dict(env,FLITZ_PUSH_BEFORE="ba04210d036767adba0d6d4c6b94a3a46366259c"))
                cwd.assert_not_called();chain.assert_not_called();stock.assert_not_called();body.assert_not_called()

    def test_fixed_git_vectors_and_wrong_cap_reject_before_stock_or_child(self):
        cwd=Path("/invented/FlitzFS/FlitzFS")
        prefix=["--git-dir="+str(cwd/".git"), "--work-tree="+str(cwd), "--literal-pathspecs"]
        with mock.patch.object(host, "rejoin") as join, mock.patch.object(host.subprocess, "Popen") as child:
            for args, cap in ((prefix+["rev-parse","--verify","FOREIGN"],16384),
                              (prefix+["ls-files","--stage","-z","--","foreign"],16384),
                              (prefix+["rev-parse","--verify","HEAD"],True),
                              (["config","--file","/foreign","--no-includes","--null","--list"],128*1024)):
                with self.assertRaises(ValueError):
                    host.direct_git(args,cwd,object(),cap)
            join.assert_not_called()
            child.assert_not_called()

    def test_unexpected_wait_never_polls_or_captures(self):
        cwd=Path("/invented/FlitzFS/FlitzFS")
        args=["--git-dir="+str(cwd/".git"), "--work-tree="+str(cwd), "--literal-pathspecs", "rev-parse", "--verify", "HEAD"]
        proc=mock.Mock(pid=44);proc.wait.side_effect=OSError("invented")
        with mock.patch.object(host,"STICKY",False), mock.patch.object(host,"rejoin"), \
                mock.patch.object(host.os,"memfd_create",side_effect=(7,8)), \
                mock.patch.object(host.os,"fstat",side_effect=[self.marker(7,0),self.marker(8,0)]), \
                mock.patch.object(host,"mark",side_effect=lambda x:x), \
                mock.patch.object(host.subprocess,"Popen",return_value=proc), \
                mock.patch.object(host.os,"getpgid") as group, mock.patch.object(host.os,"killpg") as signal, \
                mock.patch.object(host,"capture_pair") as capture, mock.patch.object(host,"unknown",side_effect=SystemExit(79)):
            with self.assertRaises(SystemExit):
                host.direct_git(args,cwd,object())
            proc.poll.assert_not_called();group.assert_not_called();signal.assert_not_called();capture.assert_not_called()

    def test_timeout_changed_original_pid_refuses_without_poll(self):
        cwd=Path("/invented/FlitzFS/FlitzFS")
        args=["--git-dir="+str(cwd/".git"), "--work-tree="+str(cwd), "--literal-pathspecs", "rev-parse", "--verify", "HEAD"]
        proc=mock.Mock(pid=44)
        def changed(**_):
            proc.pid=77
            raise host.subprocess.TimeoutExpired("invented",25)
        proc.wait.side_effect=changed
        with mock.patch.object(host,"STICKY",False), mock.patch.object(host,"rejoin"), \
                mock.patch.object(host.os,"memfd_create",side_effect=(7,8)), \
                mock.patch.object(host.os,"fstat",side_effect=[self.marker(7,0),self.marker(8,0)]), \
                mock.patch.object(host,"mark",side_effect=lambda x:x), \
                mock.patch.object(host.subprocess,"Popen",return_value=proc), \
                mock.patch.object(host.os,"getpgid") as group, mock.patch.object(host.os,"killpg") as signal, \
                mock.patch.object(host,"capture_pair") as capture, mock.patch.object(host,"unknown",side_effect=SystemExit(79)):
            with self.assertRaises(SystemExit):
                host.direct_git(args,cwd,object())
            proc.poll.assert_not_called();group.assert_not_called();signal.assert_not_called();capture.assert_not_called()

    def test_private_config_birth_foreign_or_nonempty_refuses_before_write(self):
        base=Path("/invented")
        empty=(3,7,stat.S_IFREG | 0o400,1,host.os.geteuid(),host.os.getegid(),0,1,1)
        for wrong in (empty[:6]+(1,)+empty[7:], empty[:3]+(2,)+empty[4:]):
            with mock.patch.object(host,"chain",return_value=()), mock.patch.object(host.os,"open",return_value=7), \
                    mock.patch.object(host.os,"fstat",return_value=wrong), mock.patch.object(host,"mark",side_effect=lambda x:x), \
                    mock.patch.object(host.os,"write") as write, mock.patch.object(host.os,"pread") as read:
                with self.assertRaises(ValueError):
                    host.write_private_config(base,(),b"x")
                write.assert_not_called();read.assert_not_called()

    def test_private_config_exact_birth_body_eof_and_close(self):
        base=Path("/invented");body=b"abc"
        empty=(3,7,stat.S_IFREG | 0o400,1,host.os.geteuid(),host.os.getegid(),0,1,1)
        final=empty[:6]+(len(body),2,2)
        state={"written":False,"closed":False}
        def current():
            return final if state["written"] else empty
        def fstat(_):
            if state["closed"]:
                raise OSError(9,"invented closed")
            return current()
        def write(_,data):
            state["written"]=True
            return len(data)
        def read(_,n,o):
            return body[o:o+n] if state["written"] else b""
        def close(_):
            state["closed"]=True
        with mock.patch.object(host,"chain",return_value=()), mock.patch.object(host.os,"open",return_value=7) as birth, \
                mock.patch.object(host.os,"fstat",side_effect=fstat), mock.patch.object(host,"mark",side_effect=lambda x:x), \
                mock.patch.object(host,"named",side_effect=lambda *_:current()), mock.patch.object(host.os,"write",side_effect=write), \
                mock.patch.object(host.os,"pread",side_effect=read), mock.patch.object(host.os,"fsync") as flush, \
                mock.patch.object(host.os,"close",side_effect=close) as finish:
            self.assertEqual(host.write_private_config(base,(),body),((),final))
            birth.assert_called_once_with(base/"config.ini",host.os.O_RDWR|host.os.O_CREAT|host.os.O_EXCL|host.os.O_NOFOLLOW|host.os.O_NONBLOCK|host.os.O_CLOEXEC,0o400)
            flush.assert_called_once_with(7);finish.assert_called_once_with(7)
        self.assertTrue(state["closed"])

    def test_checkout_disabled_worktree_optional_exact_and_drift(self):
        git=Path("/invented/FlitzFS/FlitzFS/.git");p=git/"config.worktree";parents=()
        raw=b"[core]\n\tsparseCheckout = false\n\tsparseCheckoutCone = false\n[index]\n\tsparse = false\n"
        self.assertEqual(host.WORKTREE_DISABLED,raw)
        with mock.patch.object(host,"chain"), mock.patch.object(host,"named",side_effect=FileNotFoundError) as named, \
                mock.patch.object(host,"read_held") as read, mock.patch.object(host,"close") as close:
            own=host.worktree_admission(git,parents)
            self.assertEqual(own,(p,parents,None))
            self.assertEqual(host.worktree_retire(own),{"state":"absent","pin4":None})
            self.assertGreaterEqual(named.call_count,4);read.assert_not_called();close.assert_not_called()
        original=(3,7,stat.S_IFREG|0o400,1,host.os.geteuid(),host.os.getegid(),len(raw),1,1)
        row=[p,parents,original,7,raw]
        with mock.patch.object(host,"chain"),mock.patch.object(host,"named",return_value=original), \
                mock.patch.object(host,"read_held",return_value=row) as read, mock.patch.object(host,"rejoin") as join, mock.patch.object(host,"close") as close:
            own=host.worktree_admission(git,parents);read.assert_called_once_with(p,parents,host.os.geteuid(),len(raw),original)
            self.assertEqual(host.worktree_retire(own),{"state":"disabled-exact","pin4":host.pin(raw)})
            self.assertEqual(join.call_count,2);close.assert_called_once_with(row)
        for bad in (raw.replace(b"false",b"true ",1),raw+b"[include]\npath=x\n",raw.replace(b"index",b"other")):
            wrong=original[:6]+(len(bad),)+original[7:]
            with mock.patch.object(host,"chain"),mock.patch.object(host,"named",return_value=wrong), \
                    mock.patch.object(host,"read_held",return_value=[p,parents,wrong,7,bad]) as read,mock.patch.object(host,"rejoin") as join:
                with self.assertRaises(ValueError):host.worktree_admission(git,parents)
                join.assert_not_called()
                if len(bad)!=len(raw):read.assert_not_called()
        with mock.patch.object(host,"chain"),mock.patch.object(host,"named",return_value=original),mock.patch.object(host,"read_held") as read:
            with self.assertRaises(ValueError):host.worktree_rejoin((p,parents,None))
            read.assert_not_called()
        with mock.patch.object(host,"chain"),mock.patch.object(host,"rejoin",side_effect=ValueError("invented drift")),mock.patch.object(host,"close") as close:
            with self.assertRaises(ValueError):host.worktree_retire((p,parents,row))
            close.assert_not_called()
        for bad in ({"state":"absent","pin4":host.pin(raw)},{"state":"disabled-exact","pin4":host.pin(b"wrong")},{"state":"other","pin4":None}):
            with self.assertRaises(ValueError):host.worktree_summary_valid(bad)

    def test_checkout_config_extension_and_roster_refused_finitely(self):
        base=(b"core.repositoryformatversion\n0\0core.bare\nfalse\0"
              b"remote.origin.url\nhttps://github.com/strmt7/FlitzFS\0"
              b"remote.origin.fetch\n+refs/heads/*:refs/remotes/origin/*\0")
        with mock.patch.object(host,"PHASE","invented"):
            host.config_admission(base);self.assertEqual(host.PHASE,"git-config-required")
            for bad,phase in ((base+b"extensions.worktreeconfig\ntrue\0","git-config-extension"),
                              (base+b"extensions.worktreeconfig\nfalse\0","git-config-extension"),
                              (base+b"include.path\n/invented\0","git-config-value"),
                              (base+b"core.bare\nfalse\0","git-config-key"),
                              (base+b"core.filemode\nmaybe\0","git-config-value"),
                              (base[:-1],"git-config-wire"),
                              (base+b"unpaired\0","git-config-record")):
                with self.assertRaises(ValueError):host.config_admission(bad)
                self.assertEqual(host.PHASE,phase)

    def test_git_native_checkpoints_original_worktree_before_after_and_no_successor(self):
        root=Path("/invented/FlitzFS/FlitzFS");head="b"*40
        roles={**host.PINS,host.HOST_PATH:host.pin(b"invented host role")}
        paths=sorted(roles)
        tree=b"".join(("100644 blob "+roles[p][2]+"\t"+p+"\0").encode() for p in paths)
        index=b"".join(("100644 "+roles[p][2]+" 0\t"+p+"\0").encode() for p in paths)
        proof=object();trace=[]
        def use_worktree(own):
            self.assertIs(own,proof);trace.append(("join",host.PHASE))
        def execute(args,cwd,gitrow):
            trace.append(("child",host.PHASE))
            return replies.pop(0)
        for fault in (False,True):
            trace.clear();replies=[head.encode()+b"\n",b"sha1\n",b"wrong" if fault else tree,index]
            with mock.patch.object(host,"PHASE","invented"),mock.patch.object(host,"chain"),mock.patch.object(host,"rejoin"), \
                    mock.patch.object(host,"worktree_rejoin",side_effect=use_worktree),mock.patch.object(host,"direct_git",side_effect=execute):
                if fault:
                    with self.assertRaises(ValueError):host.verify_native(root,head,object(),(),object(),roles,proof)
                    self.assertEqual(host.PHASE,"git-native-tree")
                else:
                    host.verify_native(root,head,object(),(),object(),roles,proof);self.assertEqual(host.PHASE,"git-native-final")
            stages=["git-native-head","git-native-format","git-native-tree"]+([] if fault else ["git-native-index"])
            self.assertEqual([phase for k,phase in trace if k=="child"],stages)
            for phase in stages:
                i=trace.index(("child",phase));self.assertEqual(trace[i-1:i+2],[("join",phase),("child",phase),("join",phase)])



class TraceOwner(unittest.TestCase):
    def fixture(self):
        root=Path("/invented/FlitzFS/FlitzFS")
        role=host.Role.CONDITIONAL_DB.value[1]
        body=b"def action():\n    return 17\n"
        code=compile(body,str(root/role),"exec",dont_inherit=True,optimize=0)
        pins={**host.PINS,host.HOST_PATH:host.pin(b"host")}
        pins[role]=host.pin(body)
        trace=host.LineEvents(root,pins)
        row=[root/role,(),(),7,body]
        return trace,role,row,code,{}

    def test_code_objects_nested_exact_identity_and_positive_lines(self):
        t,p,row,code,ns=self.fixture()
        t.admit(p,row,code,ns);t.active=True
        nested=next(c for c in code.co_consts if type(c) is types.CodeType)
        self.assertTrue(t.observe(nested,ns,"call",1))
        self.assertTrue(t.observe(nested,ns,"line",2))
        self.assertTrue(t.observe(nested,ns,"line",2))
        self.assertEqual(t.roles[p],(2,{2}))
        self.assertIs(t.codes[id(nested)][0],nested)
        self.assertIs(t.codes[id(nested)][1],ns)

    def test_foreign_same_filename_and_wrong_globals_never_credit(self):
        t,p,row,code,ns=self.fixture()
        t.admit(p,row,code,ns);t.active=True
        nested=next(c for c in code.co_consts if type(c) is types.CodeType)
        foreign=nested.replace()
        self.assertIsNot(foreign,nested)
        self.assertEqual(foreign.co_filename,nested.co_filename)
        self.assertFalse(t.observe(foreign,ns,"line",2))
        with self.assertRaises(ValueError):t.observe(nested,{},"line",2)
        self.assertEqual(t.roles[p][1],set())

    def test_role_pin_duplicate_and_line_bounds_refused(self):
        t,p,row,code,ns=self.fixture()
        for role,wrong in ((host.Role.CONDITIONAL_TEST.value[1],row),(p,[*row[:4],b"wrong"])):
            with self.assertRaises(ValueError):t.admit(role,wrong,code,ns)
        self.assertEqual(t.roles,{})
        t.admit(p,row,code,ns);t.active=True
        with self.assertRaises(ValueError):t.admit(p,row,code,ns)
        nested=next(c for c in code.co_consts if type(c) is types.CodeType)
        for line in (0,-1,3,True):
            with self.assertRaises(ValueError):t.observe(nested,ns,"line",line)
        self.assertEqual(t.roles[p][1],set())

    def test_trace_guard_requires_exact_callback_and_main_thread(self):
        t,p,row,code,ns=self.fixture();t.active=True
        with mock.patch.object(t,"same_thread") as same, mock.patch.object(host.sys,"getprofile",return_value=None):
            with mock.patch.object(host.sys,"gettrace",return_value=t.callback):
                t.guard();same.assert_called_once_with()
            for foreign in (None,object()):
                with mock.patch.object(host.sys,"gettrace",return_value=foreign):
                    with self.assertRaises(ValueError):t.guard()
            with mock.patch.object(host.sys,"gettrace",return_value=t.callback), \
                    mock.patch.object(host.sys,"getprofile",return_value=object()):
                with self.assertRaises(ValueError):t.guard()
        original=t.thread;t.thread=original+1
        try:
            with self.assertRaises(ValueError):t.same_thread()
        finally:t.thread=original

    def test_start_never_replaces_existing_trace_or_profile(self):
        t,p,row,code,ns=self.fixture()
        for trace,profile in ((object(),None),(None,object())):
            with mock.patch.object(t,"same_thread"), mock.patch.object(host.sys,"gettrace",return_value=trace), \
                    mock.patch.object(host.sys,"getprofile",return_value=profile), \
                    mock.patch.object(host.sys,"settrace") as settrace:
                with self.assertRaises(ValueError):t.start()
                settrace.assert_not_called();self.assertFalse(t.active)

    def test_receipt_birth_refuses_nonempty_or_foreign_before_body(self):
        base=Path("/invented");empty=(3,7,stat.S_IFREG | 0o400,1,host.os.geteuid(),host.os.getegid(),0,1,1)
        for wrong in (empty[:6]+(1,)+empty[7:],empty[:3]+(2,)+empty[4:]):
            with mock.patch.object(host,"STICKY",False), mock.patch.object(host,"chain",return_value=()), \
                    mock.patch.object(host.Path,"lstat",side_effect=FileNotFoundError), \
                    mock.patch.object(host.os,"open",return_value=7), mock.patch.object(host.os,"fstat",return_value=wrong), \
                    mock.patch.object(host,"mark",side_effect=lambda x:x), mock.patch.object(host.os,"pread") as read, \
                    mock.patch.object(host.os,"write") as write:
                with self.assertRaises(ValueError):host.birth_trace_receipt(base,())
                read.assert_not_called();write.assert_not_called()

    def test_receipt_rejoin_exact_write_close_and_empty_refusal_no_write(self):
        base=Path("/invented");body=b"synthetic"
        empty=(3,7,stat.S_IFREG | 0o400,1,host.os.geteuid(),host.os.getegid(),0,1,1)
        for payload in (body,None):
            final=empty[:6]+(len(body),2,2);state={"written":False,"closed":False}
            def current():return final if state["written"] else empty
            def fstat(_):
                if state["closed"]:raise OSError(9,"invented closed")
                return current()
            def write(_,data):
                state["written"]=True;return len(data)
            def read(_,n,o):return body[o:o+n] if state["written"] else b""
            def close(_):state["closed"]=True
            with mock.patch.object(host,"STICKY",False), mock.patch.object(host,"chain",return_value=()), \
                    mock.patch.object(host.Path,"lstat",side_effect=FileNotFoundError), \
                    mock.patch.object(host.os,"open",return_value=7) as birth, \
                    mock.patch.object(host.os,"fstat",side_effect=fstat), mock.patch.object(host,"mark",side_effect=lambda x:x), \
                    mock.patch.object(host,"named",side_effect=lambda *_:current()), \
                    mock.patch.object(host.os,"write",side_effect=write) as write_mock, \
                    mock.patch.object(host.os,"pread",side_effect=read), mock.patch.object(host.os,"fsync") as flush, \
                    mock.patch.object(host.os,"close",side_effect=close) as finish:
                row=host.birth_trace_receipt(base,())
                self.assertEqual(host.retire_trace_receipt(row,payload),len(body) if payload else 0)
                birth.assert_called_once_with(base/"trace-receipt.json",host.os.O_RDWR|host.os.O_CREAT|host.os.O_EXCL|host.os.O_NOFOLLOW|host.os.O_NONBLOCK|host.os.O_CLOEXEC,0o400)
                finish.assert_called_once_with(7)
                if payload is None:write_mock.assert_not_called();flush.assert_not_called()
                else:write_mock.assert_called_once_with(7,body);flush.assert_called_once_with(7)
            self.assertTrue(state["closed"])

    def test_test_sequence_requires_exact_begin_and_end(self):
        t,p,row,code,ns=self.fixture()
        with mock.patch.object(t,"guard"):
            with self.assertRaises(ValueError):t.begin_test("second",["first","second"])
            t.begin_test("first",["first","second"])
            with self.assertRaises(ValueError):t.begin_test("second",["first","second"])
            with self.assertRaises(ValueError):t.end_test("second")
            t.end_test("first")
            t.begin_test("second",["first","second"]);t.end_test("second")
            with self.assertRaises(ValueError):t.begin_test("second",["first","second"])
        self.assertEqual(t.started,t.stopped)


    def test_exact_image_profile_known_36_and_41(self):
        for image,profile in (("20261214.36.1","ubuntu26-cp3144-git-36.1"),
                              ("20261220.41.1","ubuntu26-cp3144-git-41.1")):
            with mock.patch.object(host.Path,"cwd") as cwd, mock.patch.object(host,"stock") as stock:
                self.assertEqual(host.image_profile("ubuntu26",image,profile),(image,profile))
                cwd.assert_not_called();stock.assert_not_called()

    def test_image_profile_mismatch_unknown_and_nonstring_refused_preio(self):
        for osname,image,profile in (("ubuntu24","20261214.36.1","ubuntu26-cp3144-git-36.1"),
            ("ubuntu26","20261214.36.1","ubuntu26-cp3144-git-41.1"),
            ("ubuntu26","20261220.41.1","ubuntu26-cp3144-git-36.1"),
            ("ubuntu26","20261214.36.2","ubuntu26-cp3144-git-36.1"),
            ("ubuntu26","latest","ubuntu26-cp3144-git-36.1"),
            ("ubuntu26",None,"ubuntu26-cp3144-git-36.1"),
            ("ubuntu26","20261214.36.1",True)):
            with mock.patch.object(host.Path,"cwd") as cwd, mock.patch.object(host,"stock") as stock:
                with self.assertRaises(ValueError):host.image_profile(osname,image,profile)
                cwd.assert_not_called();stock.assert_not_called()
