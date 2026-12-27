#!/usr/bin/env python3
"""Hostile-wheel and authoritative-digest admission regressions."""
from contextlib import redirect_stderr, redirect_stdout
import hashlib
import io
import json
import os
from pathlib import Path
import stat
import struct
import subprocess
import sys
import tempfile
import time
import unittest
from unittest.mock import patch
import warnings
import zipfile
import hosted_semantic as subject

class DaemonSupervision(unittest.TestCase):
    def fixture(self,root,wrong_threads=False):
        provider=object.__new__(subject.Provider)
        provider.root=root;provider.end=time.monotonic()+20
        provider.daemon_process=None;provider.daemon_sequence=0;provider.daemon_receipts=[]
        provider.python=Path(sys.executable);provider.ccc=root/"ccc"
        for leaf in ("mirror","runtime","fake"):(root/leaf).mkdir()
        fake=root/"fake";package=fake/"cocoindex_code";package.mkdir()
        (package/"__init__.py").write_text("")
        (fake/"torch.py").write_text("""from types import SimpleNamespace
version=SimpleNamespace(cuda=None,hip=None)
__version__='fixture'
threads=interop=0
def set_num_threads(value):
 global threads
 threads=value
def set_num_interop_threads(value):
 global interop
 interop=value
def get_num_threads():return threads
def get_num_interop_threads():return interop
""" + ("\ndef get_num_threads():return 2\n" if wrong_threads else ""))
        (package/"daemon.py").write_text("""import os,time
from pathlib import Path
def run_daemon():
 import torch
 assert torch.get_num_threads()==torch.get_num_interop_threads()==1
 pid=Path(os.environ['COCOINDEX_CODE_RUNTIME_DIR'])/'daemon.pid'
 pid.write_text(str(os.getpid()))
 while not Path(os.environ['FAKE_STOP']).exists():time.sleep(0.02)
 pid.unlink()
""")
        provider.env=dict(os.environ,PYTHONPATH=str(fake),FAKE_STOP=str(root/"stop"),PYTHONDONTWRITEBYTECODE="1",
            COCOINDEX_CODE_DAEMON_SUPERVISED="1",COCOINDEX_CODE_RUNTIME_DIR=str(root/"runtime"))
        provider.env.update(subject.PROVIDER_THREAD_ENV)
        return provider

    def test_owned_cpu_startup_and_confirmed_handoff(self):
        with tempfile.TemporaryDirectory() as raw:
            root=Path(raw);provider=self.fixture(root)
            provider.start_daemon();process=provider.daemon_process
            startup=json.loads((root/"daemon-startup-1.json").read_bytes())
            self.assertEqual(startup["pid"],process.pid)
            self.assertEqual((startup["threads"],startup["interop_threads"]),(1,1))
            self.assertEqual(startup["affinity"],sorted(os.sched_getaffinity(0)))
            self.assertEqual(startup["requested_limits"],subject.PROVIDER_THREAD_ENV)
            def stop(*args):
                (root/"stop").touch();return b"Daemon stopped.\n"
            provider.run=stop
            provider.stop_daemon()
            self.assertIsNone(provider.daemon_process);self.assertEqual(process.poll(),0)
            retirement=json.loads((root/"daemon-retirement-1.json").read_bytes())
            self.assertTrue(retirement["cli_confirmed"]);self.assertFalse(retirement["forced"])
            self.assertEqual(len(provider.daemon_receipts),2)
            # A second owned start follows only a confirmed reaped child.
            (root/"stop").unlink()
            provider.start_daemon();second=provider.daemon_process
            provider.stop_daemon()
            self.assertEqual(second.poll(),0);self.assertEqual(len(provider.daemon_receipts),4)
            self.assertTrue((root/"daemon-startup-2.json").is_file())
            self.assertTrue((root/"daemon-retirement-2.json").is_file())

    def test_unconfirmed_stop_reaps_only_owned_child(self):
        with tempfile.TemporaryDirectory() as raw:
            root=Path(raw);provider=self.fixture(root)
            provider.start_daemon();process=provider.daemon_process
            provider.run=lambda *args:b"Unconfirmed\n"
            with self.assertRaisesRegex(RuntimeError,"retirement unconfirmed"):provider.stop_daemon()
            self.assertIsNotNone(process.poll());self.assertIsNone(provider.daemon_process)
            retirement=json.loads((root/"daemon-retirement-1.json").read_bytes())
            self.assertTrue(retirement["forced"]);self.assertFalse(retirement["cli_confirmed"])

    def test_mismatched_pid_never_requests_other_daemon_stop(self):
        with tempfile.TemporaryDirectory() as raw:
            root=Path(raw);provider=self.fixture(root)
            provider.start_daemon();process=provider.daemon_process
            (root/"runtime/daemon.pid").write_text(str(process.pid+1))
            provider.run=lambda *args:self.fail("unowned daemon stop requested")
            with self.assertRaisesRegex(RuntimeError,"owned semantic daemon PID differs"):provider.stop_daemon()
            self.assertIsNotNone(process.poll());self.assertIsNone(provider.daemon_process)

    def test_startup_refuses_wrong_actual_threads(self):
        with tempfile.TemporaryDirectory() as raw:
            root=Path(raw);provider=self.fixture(root,wrong_threads=True)
            with self.assertRaisesRegex(RuntimeError,"exited before CPU admission"):provider.start_daemon()
            self.assertFalse((root/"daemon-startup-1.json").exists())
            with self.assertRaisesRegex(RuntimeError,"did not exit cleanly"):provider.stop_daemon()
            self.assertIsNone(provider.daemon_process)

    def test_startup_refuses_wrong_requested_core_limit_before_daemon_import(self):
        with tempfile.TemporaryDirectory() as raw:
            root=Path(raw);provider=self.fixture(root)
            provider.env["COCOINDEX_MAX_INFLIGHT_COMPONENTS"]="2"
            with self.assertRaisesRegex(RuntimeError,"exited before CPU admission"):provider.start_daemon()
            self.assertFalse((root/"daemon-startup-1.json").exists())
            self.assertFalse((root/"runtime/daemon.pid").exists())
            with self.assertRaisesRegex(RuntimeError,"did not exit cleanly"):provider.stop_daemon()
            self.assertIsNone(provider.daemon_process)

    def test_zero_chunk_and_nonzero_command_retry_only_on_confirmed_pressure(self):
        complete=b"Indexing: 31 files listed | error: 0\nIndex stats:\n  Chunks: 200\n"
        for nonzero in (False,True):
            for increased in (False,True):
                with self.subTest(nonzero=nonzero,increased=increased),tempfile.TemporaryDirectory() as raw:
                    root=Path(raw);provider=object.__new__(subject.Provider)
                    provider.root=root;provider.ccc=root/"ccc";calls=[]
                    (root/"runtime").mkdir();(root/"runtime/daemon.log").write_text("thread refusal")
                    provider.stop_daemon=lambda:calls.append("stop")
                    provider.start_daemon=lambda:calls.append("start")
                    def run(*args):
                        calls.append("index")
                        if calls.count("index")>1:return complete
                        if nonzero:raise subject.SemanticCommandFailure("index failed")
                        return b"Indexing: 31 files listed | error: 31\nIndex stats:\n  Chunks: 0\n"
                    provider.run=run
                    with patch.object(subject,"task_refusals",side_effect=[3,10 if increased else 3,10 if increased else 3]):
                        with redirect_stdout(io.StringIO()):
                            if increased:provider.index_sources(root)
                            else:
                                with self.assertRaises(RuntimeError):provider.index_sources(root)
                    self.assertEqual(calls,["index","stop","start","index"] if increased else ["index"])
                    self.assertEqual((root/"index-retry-trigger.json").exists(),increased)


class QueryGroups(unittest.TestCase):
    def test_closed_groups_preserve_default_and_bound_maintenance_queries(self):
        self.assertEqual(set(subject.QUERY_GROUPS),{"filesystem","filesystem-smoke","maintenance","hipcomp",
                                                  "documentation","flitzzip-documentation"})
        self.assertIs(subject.QUERY_GROUPS["filesystem"],subject.QUERIES)
        self.assertIs(subject.QUERY_GROUPS["filesystem-smoke"],subject.QUERIES)
        self.assertEqual(len(subject.QUERIES),8)
        self.assertEqual(len(subject.QUERY_GROUPS["maintenance"]),2)
        self.assertEqual(len(subject.QUERY_GROUPS["hipcomp"]),2)
        for queries in subject.QUERY_GROUPS.values():
            self.assertEqual(len(queries),len(set(queries)))
            self.assertTrue(all(isinstance(query,str) and 0<len(query)<=512 for query in queries))
    def test_unreviewed_group_fails_before_source_access_or_commands(self):
        provider=object.__new__(subject.Provider)
        with self.assertRaisesRegex(RuntimeError,"unreviewed semantic query group"):
            provider.route("unused","arbitrary")

    def test_cross_source_queries_fail_before_source_access(self):
        for repository,group in (("strmt7/FlitzFS","hipcomp"),(subject.HIPCOMP_REPOSITORY,"filesystem"),
                                 ("other/repository","maintenance"),("strmt7/FlitzFS","flitzzip-documentation"),
                                 (subject.FLITZZIP_REPOSITORY,"documentation")):
            provider=object.__new__(subject.Provider);provider.repository=repository
            with self.subTest(repository=repository,group=group),\
                 self.assertRaisesRegex(RuntimeError,"source/query binding"):
                provider.route("unused",group)


class CommandLifecycle(unittest.TestCase):
    def test_cpu_affinity_respects_smaller_quota_and_sparse_cpu_set(self):
        for quota,available,selected in ((50,{4,7,9},[4]), (200,{4,7,9},[4,7]),
                                         (200,{7},[7])):
            with self.subTest(quota=quota,available=available),\
                 patch.object(os,"sched_getaffinity",side_effect=[available,set(selected)]),\
                 patch.object(os,"sched_setaffinity") as set_affinity:
                self.assertEqual(subject.bound_provider_affinity([quota,100]),selected)
                set_affinity.assert_called_once_with(0,set(selected))

    def test_cpu_affinity_refuses_unconfirmed_selection(self):
        with patch.object(os,"sched_getaffinity",side_effect=[{4,7,9},{7}]),\
             patch.object(os,"sched_setaffinity"),\
             self.assertRaisesRegex(RuntimeError,"semantic CPU affinity differs"):
            subject.bound_provider_affinity([200,100])

    def test_private_provider_process_inherits_affinity_and_thread_limits(self):
        with tempfile.TemporaryDirectory(prefix="flitzfs-semantic-affinity-",dir=os.environ["RUNNER_TEMP"]) as raw:
            script="""
import json, os, subprocess, sys
from pathlib import Path
from unittest.mock import patch
import hosted_semantic as subject
selected = subject.bound_provider_affinity((100, 100))
with patch.object(subject.venv.EnvBuilder, 'create'):
    provider = subject.Provider(Path(sys.argv[1]), Path.cwd(), len(selected))
child = '''import json, os
names = ('OMP_NUM_THREADS', 'MKL_NUM_THREADS', 'OPENBLAS_NUM_THREADS',
         'NUMEXPR_NUM_THREADS', 'TOKIO_WORKER_THREADS', 'COCOINDEX_MAX_INFLIGHT_COMPONENTS',
         'PYTHON_CPU_COUNT')
print(json.dumps([sorted(os.sched_getaffinity(0)), [os.environ[name] for name in names]]))'''
observed = subprocess.check_output([sys.executable, '-c', child], env=provider.env, timeout=5)
print(json.dumps([selected, json.loads(observed)]))
"""
            env=dict(os.environ,PYTHONDONTWRITEBYTECODE="1",GITHUB_SHA="1"*40)
            observed=subprocess.check_output([sys.executable,"-c",script,raw],env=env,
                cwd=Path(subject.__file__).parent,timeout=10)
            expected=[min(os.sched_getaffinity(0))]
            self.assertEqual(json.loads(observed),[expected,[expected,["1"]*7]])

    def test_two_cpu_profile_keeps_cpu_count_but_serializes_resource_intensive_components(self):
        with tempfile.TemporaryDirectory() as raw,patch.object(subject.venv.EnvBuilder,"create"),\
             patch.dict(os.environ,{"GITHUB_SHA":"1"*40}):
            provider=subject.Provider(Path(raw),Path.cwd(),2)
            self.assertEqual(provider.env["PYTHON_CPU_COUNT"],"2")
            expected={name:"1" for name in ("OMP_NUM_THREADS","MKL_NUM_THREADS","OPENBLAS_NUM_THREADS",
                "NUMEXPR_NUM_THREADS","TOKIO_WORKER_THREADS","COCOINDEX_MAX_INFLIGHT_COMPONENTS")}
            self.assertEqual(subject.PROVIDER_THREAD_ENV,expected)
            self.assertEqual({name:provider.env[name] for name in expected},expected)

    def test_exact_core_profile_requires_observed_version_and_archive_digest(self):
        version="1.4.1"
        sha="cc76799313d2497cca2a653bbe40c8c1f2c024137f60f5ddabe751cab5c0faf3"
        subject.admit_provider_core(version,sha)
        for other_version,other_sha in (("1.4.0",sha),("1.4.2",sha),(version,"a"*64),(None,sha),(version,None)):
            with self.subTest(version=other_version,sha=other_sha),\
                 self.assertRaisesRegex(RuntimeError,"core exact concurrency profile differs"):
                subject.admit_provider_core(other_version,other_sha)

    def test_resource_usage_preserves_available_kernel_counters(self):
        counters={"pids.events":"max 1\n","memory.peak":"1234\n","memory.events":"oom 0\n"}

        def read(path,encoding):
            self.assertEqual(encoding,"ascii")
            if path.name not in counters:
                raise FileNotFoundError(path)
            return counters[path.name]

        with patch.object(Path,"read_text",read):
            self.assertEqual(subject.cgroup_usage(Path("/scope")),
                             {name:value.strip() for name,value in counters.items()})

    def route_fixture(self,root,source=b"int source=1;\n"):
        provider=object.__new__(subject.Provider)
        provider.root=root;provider.repo=root/"source";provider.repo.mkdir()
        provider.repository="strmt7/FlitzFS";provider.ccc=root/"ccc"
        provider.start_daemon=lambda:None
        provider.stop_daemon=provider.request_daemon_stop
        provider.daemon_receipts=[]
        for leaf in ("config","mirror","runtime"):(root/leaf).mkdir()
        (provider.repo/"source.cpp").write_bytes(source)
        provider.inventory=lambda paths=None:[dict(path="source.cpp",bytes=len(source),sha256=subject.digest(source))]
        return provider

    def test_timeout_records_partial_outputs_and_allows_next_command(self):
        with tempfile.TemporaryDirectory(prefix="flitzfs-semantic-command-",dir=os.environ["RUNNER_TEMP"]) as raw:
            provider=object.__new__(subject.Provider)
            provider.root=Path(raw);provider.end=time.monotonic()+15
            provider.log_number=0;provider.commands=[];provider.env={}
            command=[sys.executable,"-c","import sys,time; print('partial',flush=True); "
                "print('diagnostic',file=sys.stderr,flush=True); time.sleep(20)"]
            with redirect_stdout(io.StringIO()),self.assertRaises(subprocess.TimeoutExpired):
                provider.run(command,2,json_output=True)
            receipt=json.loads((provider.root/"command-receipt-current.json").read_bytes())
            self.assertEqual(receipt,provider.commands[0])
            self.assertEqual(receipt["argv"],command)
            self.assertEqual(receipt["deadline_seconds"],2)
            self.assertIsNone(receipt["returncode"])
            self.assertTrue(receipt["timed_out"])
            for name,field,expected in (("log","sha256",b"partial\n"),
                    ("stderr_log","stderr_sha256",b"diagnostic\n")):
                content=(provider.root/receipt[name]).read_bytes()
                self.assertEqual(content,expected)
                self.assertEqual(receipt[field],hashlib.sha256(content).hexdigest())
            self.assertEqual(provider.run([sys.executable,"-c","print('then')"],5),b"then\n")
            self.assertFalse(provider.commands[1]["timed_out"])

    def test_index_timeout_attempts_daemon_stop_and_preserves_original_failure(self):
        with tempfile.TemporaryDirectory(prefix="flitzfs-semantic-index-",dir=os.environ["RUNNER_TEMP"]) as raw:
            root=Path(raw)
            provider=self.route_fixture(root)
            calls=[]
            def run(args,seconds,cwd):
                calls.append((args,seconds,cwd))
                if args[1]=="index":raise subprocess.TimeoutExpired(args,seconds)
                return b"Warning: daemon may not have stopped cleanly.\n"
            provider.run=run
            with redirect_stderr(io.StringIO()) as stderr,self.assertRaises(subprocess.TimeoutExpired):
                provider.route("fixture-model")
            self.assertEqual(calls,[([provider.ccc,"index"],360,root/"mirror"),
                ([provider.ccc,"daemon","stop"],30,root/"mirror")])
            self.assertIn("semantic daemon retirement unconfirmed",stderr.getvalue())
            self.assertFalse((root/"routing-receipt.json").exists())
            self.assertFalse((root/"daemon-failure-tail.log").exists())

    def test_partial_index_reports_native_summary_and_retains_bounded_diagnostic(self):
        with tempfile.TemporaryDirectory(prefix="flitzfs-semantic-index-",dir=os.environ["RUNNER_TEMP"]) as raw:
            root=Path(raw)
            provider=self.route_fixture(root)
            output=b"Indexing: 31 files listed | 30 added, error: 1\n\nIndex stats:\n  Chunks: 2049\n"
            diagnostic=b"past\n"*20000+b"source.cpp did not index\n"
            (root/"runtime/daemon.log").write_bytes(diagnostic)
            calls=[]
            def run(args,seconds,cwd):
                calls.append((args,seconds,cwd))
                return output if args[1]=="index" else b"Daemon stopped.\n"
            provider.run=run
            with redirect_stdout(io.StringIO()) as stdout,self.assertRaisesRegex(RuntimeError,"successful chunks"):
                provider.route("fixture-model")
            self.assertEqual(stdout.getvalue().strip(),output.decode().strip())
            self.assertEqual(calls,[([provider.ccc,"index"],360,root/"mirror"),
                ([provider.ccc,"daemon","stop"],30,root/"mirror")])
            self.assertEqual((root/"daemon-failure-tail.log").read_bytes(),diagnostic[-64*1024:])
            self.assertFalse((root/"routing-receipt.json").exists())

    def test_partial_index_retries_once_after_confirmed_task_refusal_and_daemon_stop(self):
        partial=b"Indexing: 31 files listed | 29 added, error: 2\nIndex stats:\n  Chunks: 2130\n"
        complete=b"Indexing: 31 files listed | 2 added, 29 unchanged, error: 0\nIndex stats:\n  Chunks: 2283\n"
        cases=(
            ("recovered",3,10,b"Daemon stopped.\n",complete,["index","daemon","index","search","search","daemon"],None),
            ("partial again",3,10,b"Daemon stopped.\n",partial,["index","daemon","index","daemon"],"successful chunks"),
            ("stop unconfirmed",3,10,b"Unconfirmed\n",complete,["index","daemon","daemon"],"retirement unconfirmed"),
            ("unchanged counter",3,3,b"Daemon stopped.\n",complete,["index","daemon"],"successful chunks"),
            ("missing baseline",None,10,b"Daemon stopped.\n",complete,["index","daemon"],"successful chunks"),
        )
        for label,before,after,stop,second,expected,failure in cases:
            with self.subTest(case=label),tempfile.TemporaryDirectory(
                    prefix="flitzfs-semantic-retry-",dir=os.environ["RUNNER_TEMP"]) as raw:
                root=Path(raw)
                provider=self.route_fixture(root)
                provider.commit=provider.workflow_commit="1"*40
                provider.commands=[]
                group=root/"cgroup"
                group.mkdir()
                events=group/"pids.events"
                if before is not None:
                    events.write_text(f"max {before}\n",encoding="ascii")
                (root/"runtime/daemon.log").write_bytes(b"first attempt could not start a thread\n")
                response=subject.encoded(dict(success=True,results=[dict(file_path="source.cpp",start_line=1,
                    end_line=1,score=0.75,content="int source=1;")]))
                calls=[]

                def run(args,seconds,cwd,**options):
                    self.assertEqual(cwd,root/"mirror")
                    calls.append(args[1])
                    if args[1]=="index":
                        if calls.count("index")==1:
                            events.write_text(f"max {after}\n",encoding="ascii")
                            return partial
                        return second
                    if args[1]=="search":
                        return response
                    return stop

                provider.run=run
                with redirect_stdout(io.StringIO()),redirect_stderr(io.StringIO()):
                    if failure:
                        with self.assertRaisesRegex(RuntimeError,failure):
                            provider.route("fixture-model","maintenance",group=group)
                    else:
                        provider.route("fixture-model","maintenance",group=group)
                self.assertEqual(calls,expected)
                self.assertEqual((root/"routing-receipt.json").exists(),failure is None)
                self.assertEqual((root/"search-0.json").exists(),failure is None)
                if before is not None and after>before:
                    trigger=json.loads((root/"index-retry-trigger.json").read_bytes())
                    self.assertEqual(trigger,dict(task_refusals_before=before,task_refusals_after=after,
                        partial_errors=2,partial_chunks=2130,command_failed=False))
                    self.assertEqual((root/"daemon-index-retry-tail.log").read_bytes(),
                        b"first attempt could not start a thread\n")
                else:
                    self.assertFalse((root/"index-retry-trigger.json").exists())

    def test_search_requires_nonempty_content_within_the_reported_lines(self):
        source=b"int source=1;\nint other=2;\n"
        cases=((source.decode().strip(),1,2,True),('int source=1;',2,2,False),('  ',1,1,False))
        for content,start,end,valid in cases:
            with self.subTest(content=content,start=start,end=end), tempfile.TemporaryDirectory(
                    prefix="flitzfs-semantic-range-",dir=os.environ["RUNNER_TEMP"]) as raw:
                root=Path(raw)
                provider=self.route_fixture(root,source)
                provider.commit=provider.workflow_commit="1"*40
                provider.commands=[]
                response=subject.encoded(dict(success=True,results=[dict(file_path="source.cpp",
                    start_line=start,end_line=end,score=0.75,content=content)]))

                def run(args,seconds,cwd,**options):
                    if args[1]=="index":return b"error: 0\n  Chunks: 1\n"
                    if args[1]=="search":return response
                    return b"Daemon stopped.\n"

                provider.run=run
                with redirect_stdout(io.StringIO()):
                    if valid:
                        provider.route("fixture-model", "maintenance")
                    else:
                        with self.assertRaisesRegex(RuntimeError,"reported source lines"):
                            provider.route("fixture-model", "maintenance")
                self.assertEqual((root/"search-0.json").exists(),valid)
                self.assertEqual((root/"routing-receipt.json").exists(),valid)


class DocumentationInventory(unittest.TestCase):
    def test_documentation_inventory_excludes_code_and_preserves_exact_bytes(self):
        with tempfile.TemporaryDirectory(prefix="flitzfs-doc-index-",dir=os.environ["RUNNER_TEMP"]) as raw:
            root=Path(raw);(root/"docs").mkdir()
            (root/"README.md").write_bytes(b"# User entry\n")
            (root/"docs"/"guide.md").write_bytes(b"# Developer entry\n")
            (root/"core.cpp").write_bytes(b"int excluded;\n")
            (root/"CMakeLists.txt").write_bytes(b"# excluded\n")
            provider=object.__new__(subject.Provider)
            provider.repo=root;provider.repository="strmt7/FlitzFS";provider.documentation=True
            provider.run=lambda *args:(b"README.md\0docs/guide.md\0core.cpp\0CMakeLists.txt\0")
            rows=provider.inventory()
            self.assertEqual([r["path"] for r in rows],["README.md","docs/guide.md"])
            self.assertEqual(rows[0]["sha256"],subject.digest(b"# User entry\n"))
            provider.documentation=False
            self.assertEqual([r["path"] for r in provider.inventory()],["CMakeLists.txt","core.cpp"])

class SourceBinding(unittest.TestCase):
    def setUp(self):
        self.fixture=tempfile.TemporaryDirectory(prefix="flitzfs-source-binding-",dir=os.environ["RUNNER_TEMP"])
        self.root=Path(self.fixture.name);self.repo=self.root/"workspace";self.repo.mkdir()
        self.env=os.environ.copy();self.env.update(GIT_CONFIG_NOSYSTEM="1",GIT_CONFIG_GLOBAL=os.devnull)
        self.calls=[]
        self.git_run(["git","-C",self.repo,"init","--initial-branch=main"])
        (self.repo/"core.cpp").write_text("int source_binding_fixture=1;\n",encoding="utf-8")
        self.git_run(["git","-C",self.repo,"add","core.cpp"])
        self.git_run(["git","-C",self.repo,"-c","user.name=FlitzFS fixture",
                  "-c","user.email=qualification@example.invalid","commit","-m","Private qualification fixture"])
        self.commit=self.git_run(["git","-C",self.repo,"rev-parse","HEAD"]).decode().strip()
        self.calls.clear()
    def tearDown(self):
        self.fixture.cleanup() # Only the newly created disposable-VM fixture.
    def git_run(self,args,seconds=30):
        self.calls.append([str(x) for x in args])
        result=subprocess.run([str(x) for x in args],cwd=self.root,env=self.env,
                              capture_output=True,timeout=seconds,check=False)
        if result.returncode:raise RuntimeError("fixture Git command failed")
        return result.stdout
    def provider(self,repository="strmt7/FlitzFS"):
        provider=object.__new__(subject.Provider)
        provider.repo=self.repo;provider.root=self.root;provider.run=self.git_run
        provider.repository=repository;provider.commit=subject.HIPCOMP_COMMIT
        return provider
    def test_exact_default_source_and_clean_git_root(self):
        repo,repository,commit=subject.source_selection(self.repo,"filesystem",self.commit)
        self.assertEqual((repo,repository,commit),(self.repo,"strmt7/FlitzFS",self.commit))
        subject.verify_checkout(self.git_run,repo,commit)
        self.assertEqual(len(self.calls),3)
    def test_closed_candidate_identity_ignores_workflow_revision(self):
        path=self.repo/".ci-hipcomp";path.mkdir()
        selected=subject.source_selection(self.repo,"hipcomp",self.commit)
        self.assertEqual(selected,(path,subject.HIPCOMP_REPOSITORY,subject.HIPCOMP_COMMIT))
        self.assertNotEqual(selected[2],self.commit);self.assertEqual(self.calls,[])
    def test_missing_linked_and_foreign_candidate_roots_reject(self):
        with self.assertRaisesRegex(RuntimeError,"candidate checkout boundary"):
            subject.source_selection(self.repo,"hipcomp",self.commit)
        foreign=self.root/"foreign";foreign.mkdir()
        (self.repo/".ci-hipcomp").symlink_to(foreign,target_is_directory=True)
        with self.assertRaisesRegex(RuntimeError,"candidate checkout boundary"):
            subject.source_selection(self.repo,"hipcomp",self.commit)
        self.assertEqual(self.calls,[])
    def test_invalid_source_ids_fail_before_git_or_path_selection(self):
        for value in ("main","A"*40,"0"*39,"../outside"):
            with self.subTest(value=value),self.assertRaisesRegex(RuntimeError,"invalid source identity"):
                subject.verify_checkout(self.git_run,self.repo,value)
            with self.assertRaisesRegex(RuntimeError,"invalid workflow identity"):
                subject.source_selection(self.repo,"filesystem",value)
        self.assertEqual(self.calls,[])
    def test_wrong_revision_and_nested_root_cannot_be_mislabeled(self):
        with self.assertRaisesRegex(RuntimeError,"source commit differs"):
            subject.verify_checkout(self.git_run,self.repo,"0"*40)
        nested=self.repo/"nested";nested.mkdir()
        with self.assertRaisesRegex(RuntimeError,"source Git root differs"):
            subject.verify_checkout(self.git_run,nested,self.commit)
    def test_unstaged_source_change_rejects(self):
        (self.repo/"core.cpp").write_text("int changed_source=2;\n",encoding="utf-8")
        with self.assertRaisesRegex(RuntimeError,"fixture Git command failed"):
            subject.verify_checkout(self.git_run,self.repo,self.commit)
    def test_staged_source_change_rejects(self):
        (self.repo/"core.cpp").write_text("int changed_source=3;\n",encoding="utf-8")
        self.git_run(["git","-C",self.repo,"add","core.cpp"])
        with self.assertRaisesRegex(RuntimeError,"fixture Git command failed"):
            subject.verify_checkout(self.git_run,self.repo,self.commit)
    def test_cuda_inventory_is_candidate_only_and_excludes_oracles(self):
        for name in ("include/api.h","include/codec.cuh","src/codec.cu","src/test/oracle.cu",
                     "tests/oracle.cu",".github/untrusted.py"):
            path=self.repo/name;path.parent.mkdir(parents=True,exist_ok=True)
            path.write_text("int indexed_fixture=4;\n",encoding="utf-8")
        self.git_run(["git","-C",self.repo,"add","."])
        normal=self.provider().inventory()
        self.assertEqual({row["path"] for row in normal},{"core.cpp","include/api.h"})
        candidate=self.provider(subject.HIPCOMP_REPOSITORY).inventory()
        self.assertEqual({row["path"] for row in candidate},
                         {"core.cpp","include/api.h","include/codec.cuh","src/codec.cu"})
        self.assertTrue(all(len(row["sha256"])==64 for row in candidate))
    def test_tracked_source_links_reject(self):
        (self.repo/"alias.hpp").symlink_to(self.repo/"core.cpp")
        self.git_run(["git","-C",self.repo,"add","alias.hpp"])
        with self.assertRaisesRegex(RuntimeError,"source path escaped"):
            self.provider().inventory()
    def test_curated_inventory_requires_every_selected_tracked_path(self):
        provider=self.provider()
        self.assertEqual([row["path"] for row in provider.inventory({"core.cpp"})],["core.cpp"])
        with self.assertRaisesRegex(RuntimeError,"curated semantic inventory is incomplete"):
            provider.inventory({"core.cpp","missing.cpp"})
    def test_notice_digest_and_exclusive_creation(self):
        data=b"Private fixture notice\n";(self.repo/"LICENSE").write_bytes(data)
        spec=(("LICENSE","candidate-notice.txt",hashlib.sha256(data).hexdigest()),)
        provider=self.provider(subject.HIPCOMP_REPOSITORY)
        with patch.object(subject,"HIPCOMP_NOTICES",spec):
            provider.candidate_notices()
            self.assertEqual((self.root/"candidate-notice.txt").read_bytes(),data)
            receipt=subject.read_json(self.root/"source-notices.json")
            self.assertEqual(receipt["repository"],subject.HIPCOMP_REPOSITORY)
            self.assertEqual(receipt["commit"],subject.HIPCOMP_COMMIT)
            with self.assertRaises(FileExistsError):provider.candidate_notices()
        self.assertEqual((self.root/"candidate-notice.txt").read_bytes(),data)
    def test_wrong_notice_bytes_reject_before_output(self):
        (self.repo/"LICENSE").write_text("different notice\n",encoding="utf-8")
        with patch.object(subject,"HIPCOMP_NOTICES",(("LICENSE","candidate-notice.txt","0"*64),)),\
             self.assertRaisesRegex(RuntimeError,"notice digest differs"):
            self.provider(subject.HIPCOMP_REPOSITORY).candidate_notices()
        self.assertFalse((self.root/"candidate-notice.txt").exists())
    def test_linked_notice_rejects_before_output(self):
        target=self.root/"notice.txt";target.write_text("owned fixture\n",encoding="utf-8")
        (self.repo/"LICENSE").symlink_to(target)
        with self.assertRaisesRegex(RuntimeError,"notice boundary"):
            self.provider(subject.HIPCOMP_REPOSITORY).candidate_notices()
        self.assertFalse((self.root/"upstream-hipcomp-LICENSE.txt").exists())

class Admission(unittest.TestCase):
    def setUp(self):
        self.fixture=tempfile.TemporaryDirectory(prefix="flitzfs-semantic-admission-",dir=os.environ["RUNNER_TEMP"])
        self.root=Path(self.fixture.name)
        self.provider=object.__new__(subject.Provider)
        self.provider.root=self.root
        self.provider.end=time.monotonic()+30
        self.provider.expanded_bytes=0
        self.provider.wheel_entries=0
        self.provider.downloads=[]
    def tearDown(self):
        self.fixture.cleanup() # Only this fresh disposable-VM fixture.
    def wheel(self,names):
        path=self.root/"candidate.whl"
        with warnings.catch_warnings():
            warnings.simplefilter("ignore",UserWarning) # Deliberately duplicate ZIP entries.
            with zipfile.ZipFile(path,"w") as archive:
                for name in names:
                    # Preserve literal hostile bytes in the archive on every
                    # host; ZipInfo's constructor normalizes Windows slashes.
                    entry=zipfile.ZipInfo(name);entry.filename=name
                    archive.writestr(entry,b"x")
        return path
    def test_valid_wheel_and_aggregate_accounting(self):
        path=self.wheel(["package/module.py","package.dist-info/METADATA"])
        self.provider.wheel_admit(path)
        self.assertEqual(self.provider.wheel_entries,2)
        self.assertEqual(self.provider.expanded_bytes,2)
        self.provider.expanded_bytes=4*subject.GIB
        with self.assertRaisesRegex(RuntimeError,"expanded budget"):self.provider.wheel_admit(path)
    def test_path_aliases_traversal_and_duplicates(self):
        for name in ("../escape.py","/absolute.py","C:/drive.py","a\\b.py","a//b.py","a/./b.py"):
            with self.subTest(name=name):
                path=self.wheel([name])
                with self.assertRaisesRegex(RuntimeError,"wheel path"):self.provider.wheel_admit(path)
                path.unlink()
        path=self.wheel(["same.py","same.py"])
        with self.assertRaisesRegex(RuntimeError,"duplicate"):self.provider.wheel_admit(path)
    def test_symlink_and_false_expansion(self):
        path=self.root/"link.whl"
        info=zipfile.ZipInfo("link.py");info.create_system=3
        info.external_attr=(stat.S_IFLNK|0o777)<<16
        with zipfile.ZipFile(path,"w") as archive:archive.writestr(info,b"../outside")
        with self.assertRaisesRegex(RuntimeError,"link/special"):self.provider.wheel_admit(path)
        path=self.wheel(["tiny.py"])
        data=bytearray(path.read_bytes());central=data.index(b"PK\x01\x02")
        struct.pack_into("<I",data,central+24,2*subject.GIB)
        path.write_bytes(data)
        with self.assertRaisesRegex(RuntimeError,"member budget"):self.provider.wheel_admit(path)
    def test_report_digest_forms_and_conflicts(self):
        value="1"*64
        self.assertEqual(self.provider.package_digest("example","1",{"archive_info":{"hashes":{"sha256":value}}},0),value)
        self.assertEqual(self.provider.package_digest("example","1",{"archive_info":{"hash":"sha256="+value}},0),value)
        with self.assertRaisesRegex(RuntimeError,"conflicting"):
            self.provider.package_digest("example","1",{"archive_info":{"hashes":{"sha256":value},
                "hash":"sha256:"+"2"*64}},0)
        with self.assertRaisesRegex(RuntimeError,"invalid"):
            self.provider.package_digest("example","1",{"archive_info":{"hashes":{"sha256":"short"}}},0)
    def test_unhashed_report_requires_matching_authority(self):
        url="https://files.pythonhosted.org/example.whl";value="2"*64
        metadata={"urls":[{"url":url,"packagetype":"bdist_wheel","digests":{"sha256":value}}]}
        with patch.object(self.provider,"native_json",return_value=metadata) as capture:
            self.assertEqual(self.provider.package_digest("example","1",{"url":url},3),value)
            self.assertIn("https://pypi.org/pypi/example/1/json",capture.call_args.args[0])
        for metadata in ({"urls":[]},{"urls":[{"url":url+"-other","packagetype":"bdist_wheel",
                                             "digests":{"sha256":value}}]}):
            with patch.object(self.provider,"native_json",return_value=metadata):
                with self.assertRaisesRegex(RuntimeError,"unique official"):
                    self.provider.package_digest("example","1",{"url":url},3)
    def test_cpu_vendor_index_digest_is_exact_and_unambiguous(self):
        value="3"*64
        url="https://download.pytorch.org/whl/cpu/torch-1%2Bcpu-cp314.whl"
        index=self.root/"torch-index.native.log"
        index.write_text('<a href="'+url+"#sha256="+value+'">wheel</a>',encoding="utf-8")
        self.assertEqual(self.provider.package_digest("torch","1+cpu",{"url":url},0),value)
        index.write_text('<a href="'+url+"#sha256="+value+'">one</a>'+
            '<a href="'+url+"#sha256="+"4"*64+'">two</a>',encoding="utf-8")
        with self.assertRaisesRegex(RuntimeError,"unique official"):
            self.provider.package_digest("torch","1+cpu",{"url":url},0)
        with self.assertRaisesRegex(RuntimeError,"unreviewed origin"):
            self.provider.package_digest("torch","1+cpu",
                {"url":url.replace("download.pytorch.org","files.pythonhosted.org")},0)
    def test_actual_mismatched_download_is_retained_and_rejected(self):
        class Response(io.BytesIO):
            status=200
            headers={"Content-Length":"5"}
            def geturl(self):return "https://files.pythonhosted.org/candidate.whl"
        target=self.root/"candidate.whl"
        free=type("Space",(),{"free":100*subject.GIB})()
        with patch.object(subject.shutil,"disk_usage",return_value=free),\
             patch.object(subject.urllib.request,"urlopen",return_value=Response(b"bytes")):
            with self.assertRaisesRegex(RuntimeError,"digest differs"):
                self.provider.download("https://files.pythonhosted.org/candidate.whl",target,1024,"0"*64)
        self.assertEqual(target.read_bytes(),b"bytes")
        self.assertFalse(self.provider.downloads[-1]["success"])
        self.assertEqual(self.provider.downloads[-1]["partial_sha256"],hashlib.sha256(b"bytes").hexdigest())
        self.assertTrue((self.root/"download-1.json").is_file())
if __name__=="__main__":
    unittest.main()
