"""Exercise Job accounting with fixed in-memory API responses."""
import ctypes
import io
import json
import sys
import unittest
from contextlib import nullcontext
from types import SimpleNamespace as NS
from unittest.mock import MagicMock, Mock, patch

import windows_run as runner


class AccountingBoundary(unittest.TestCase):
    def _run(self, rows, expected, trace, *, grace="inactive", residual=0,
             error=None, retired=True, timeout=False, cleanup=None, exit_ok=True, limits_ok=True):
        # Only fixed returns, not a model of process behaviour. All resources inert.
        calls = []
        samples = iter(rows)
        cleanups = iter(cleanup or ())
        clock = iter(range(40))

        def tick():
            calls.append("m")
            return next(clock)

        def launch(*args):
            process = args[-1]
            process.pid, process.process, process.thread = 19, 21, 22
            return True

        def query(job, kind, target, size, returned):
            self.assertEqual((job, returned, size), (20, None, ctypes.sizeof(target)))
            if kind == 9:
                calls.append("limits")
                target.peak_job = 77
                return limits_ok
            self.assertEqual(kind, 1)
            calls.append("q")
            row = next(samples)
            if row is None:
                return False
            target.total, target.active, target.terminated = row
            index = calls.count("q")
            target.user_time, target.kernel_time = 5 + index, 8 + index
            return True

        def memory(target):
            target.total_phys = 16 << 30
            target.avail_phys = target.avail_commit = 8 << 30
            return True

        def terminate(job, code):
            self.assertEqual(job, 20)
            calls.append(str(code))
            return next(cleanups)

        def wait(handle, ms):
            self.assertEqual(handle, 21)
            calls.append(f"w{ms}")
            return 258 if timeout and ms == 100 else 0

        def get_exit(handle, result):
            self.assertEqual(handle, 21)
            calls.append("exit")
            result.value = 0
            return exit_ok

        def size_attributes(ptr, count, flags, out):
            out.value = 64
            return ptr is not None

        def member(handle, job, out):
            out.value = True
            return True

        def ok(value=True):
            return Mock(return_value=value)

        kernel = NS(
            GlobalMemoryStatusEx=Mock(side_effect=memory), CreateJobObjectW=ok(20),
            SetInformationJobObject=ok(), QueryInformationJobObject=Mock(side_effect=query),
            InitializeProcThreadAttributeList=Mock(side_effect=size_attributes),
            UpdateProcThreadAttribute=ok(),
            DeleteProcThreadAttributeList=Mock(side_effect=lambda _: calls.append("delete")),
            GetErrorMode=ok(runner._UNATTENDED_ERROR_MODE), SetErrorMode=ok(),
            CreateProcessW=Mock(side_effect=launch), IsProcessInJob=Mock(side_effect=member),
            ResumeThread=ok(1), WaitForSingleObject=Mock(side_effect=wait),
            TerminateJobObject=Mock(side_effect=terminate),
            GetExitCodeProcess=Mock(side_effect=get_exit),
            CloseHandle=Mock(side_effect=lambda h: calls.append(f"close{h}") or True))
        # ctypes layouts and local buffers only. Fake APIs receive direct targets.
        c = NS(**{name: getattr(ctypes, name) for name in (
            "Structure", "sizeof", "POINTER", "cast", "c_void_p", "c_int", "c_size_t",
            "c_longlong", "c_ulonglong", "create_string_buffer", "create_unicode_buffer")})
        c.byref = lambda value: value
        c.WinDLL = ok(kernel)
        c.get_last_error = ok(122)
        c.WinError = Mock(side_effect=lambda _: OSError("fixed failure"))

        root = MagicMock()
        root.resolve.return_value = root
        root.is_absolute.return_value = root.is_file.return_value = root.is_dir.return_value = True
        root.is_symlink.return_value = False
        root.__truediv__.return_value = root
        root.__str__.return_value = "fixture"
        log, receipt = Mock(fileno=ok(9)), io.StringIO()
        root.open.side_effect = (nullcontext(log), nullcontext(receipt))
        args = NS(output_root=root, command=["fixture"], memory_share=4,
                  cpu_percent=25, processes=6, timeout=1 if timeout else 60)
        parser = NS(add_argument=Mock(), parse_args=ok(args), error=self.fail)
        console = Mock()
        fake_os = NS(name="nt", environ={}, devnull="no-file", set_handle_inheritable=ok())
        with patch.dict(sys.modules, {"msvcrt": NS(get_osfhandle=lambda i: i)}), patch.multiple(
                runner, create=True, C=c, os=fake_os, uuid=NS(uuid4=ok(NS(hex="id"))),
                Path=ok(root), argparse=NS(ArgumentParser=ok(parser), REMAINDER="..."),
                subprocess=NS(list2cmdline=ok("fixture")), print=console,
                open=ok(nullcontext(Mock(fileno=ok(10)))),
                shutil=NS(disk_usage=ok(NS(free=8 << 30))),
                time=NS(monotonic=tick, sleep=lambda s: calls.append(f"s{s}")),
                _output_stop_reason=lambda *_: calls.append("budget")):
            status = runner.main()

        before = "m w100 " + ("m 1460 " if timeout else "") + "w2000 exit "
        after = " close20 close22 close21 delete m"
        self.assertEqual(calls, (before + trace + after).split())
        self.assertEqual((list(samples), list(cleanups)), ([], []))
        report = json.loads(receipt.getvalue())
        expected_ok = error is None and not timeout
        self.assertEqual(status, 0 if expected_ok else 1)
        console.assert_called_once()
        self.assertEqual(json.loads(console.call_args.args[0]),
                         {"success": expected_ok, "run": "fixture", **report})
        previous = dict(command=["fixture"], timeout_seconds=args.timeout,
                        memory_bytes=1792 << 20, cpu_percent=25, maximum_processes=6,
                        physical_available_bytes=8 << 30, commit_available_bytes=8 << 30,
                        reserve_bytes=1 << 30, disk_reserve_bytes=1 << 30,
                        creation_time_job=True, exit_confirmed=True, process_id=19,
                        inherited_error_mode=runner._UNATTENDED_ERROR_MODE,
                        timed_out=timeout, stop_reason="deadline" if timeout else None,
                        post_exit_grace=grace, residual_children=residual, tree_retired=retired,
                        elapsed_seconds=calls.count("m") - 1, error=error)
        if exit_ok:
            previous["exit_code"] = 0
        if "limits" in calls:
            last = calls.count("q")
            previous.update(job_user_cpu_100ns=5 + last, job_kernel_cpu_100ns=8 + last)
            if limits_ok:
                previous["peak_job_bytes"] = 77
        evidence = report.pop("job_accounting", None)
        self.assertEqual(report, previous)
        self.assertEqual(evidence, {
            key: None if sample is None else dict(total=sample[0], active=sample[1],
                                                   terminated_for_limit=sample[2])
            for key, sample in zip(("grace_last", "normal_zero", "finally_zero"), expected,
                                   strict=True)})

    def test_zero_is_an_observation_and_deadline_is_not_cleared(self):
        quiet = (1, 0, 0)
        for stop in (False, True):
            with self.subTest(timeout=stop):
                self._run([quiet, quiet], (quiet, quiet, None),
                          "m q m q limits" + ("" if stop else " budget"),
                          timeout=stop, cleanup=[True] if stop else [])

    def test_same_active_different_lifetime_counts(self):
        for total, limit in ((1, 0), (2, 0), (2, 1), (0xffffffff, 1)):
            with self.subTest(total=total, limit=limit):
                p, z = (total, 1, limit), (total, 0, limit)
                self._run([p, p, z], (p, z, None), "m q m s0.01 q m 1223 m q limits budget",
                          grace="cleanup_accepted", residual=1, cleanup=[True])

    def test_failure_never_backfills_another_site(self):
        p, z = (2, 1, 0), (2, 0, 0)
        failure = "fixed failure"
        # Checked cleanup fails; the unchecked finally request and zero are separate.
        self._run([p, p, z], (p, None, z), "m q m s0.01 q m 1223 1223 w2000 m q",
                  grace="cleanup_unconfirmed", residual=1, cleanup=[False, True], error=failure)
        # A prior positive query is not the terminal grace sample.
        self._run([p, None, z], (None, None, z), "m q m s0.01 q 1223 w2000 m q",
                  grace="not_observed", cleanup=[True], error=failure)
        # A failed ordinary poll cannot convert the previous zero to normal retirement.
        self._run([z, None, z], (z, None, z), "m q m q 1223 w2000 m q",
                  cleanup=[True], error=failure)
        self._run([z, None, None], (z, None, None), "m q m q 1223 w2000 m q",
                  cleanup=[True], retired=False, error=failure)
        # No successful class-1 query anywhere.
        self._run([None], (None, None, None), "1223 w2000 m q", exit_ok=False,
                  grace="not_observed", cleanup=[True], retired=False, error=failure)

    def test_retirement_deadline_preserves_error_for_later_zero(self):
        p, z = (2, 1, 0), (2, 0, 0)
        self._run([p, p, p, p, z], (p, None, z),
                  "m q m s0.01 q m 1223 m q m s0.01 q m 1223 w2000 m q",
                  grace="cleanup_accepted", residual=1, cleanup=[True, True],
                  error="owned process tree retirement not confirmed")

    def test_diagnostics_do_not_repair_or_decide_contradictory_counts(self):
        # Deliberately synthetic discontinuity. A reader cannot infer a history.
        p, z = (0xffffffff, 1, 1), (0, 0, 0)
        self._run([p, p, z], (p, z, None), "m q m s0.01 q m 1223 m q limits budget",
                  grace="cleanup_accepted", residual=1, cleanup=[True])

    def test_failure_after_normal_zero_does_not_create_a_finally_sample(self):
        z = (1, 0, 0)
        self._run([z, z], (z, z, None), "m q m q limits", limits_ok=False,
                  error="fixed failure")

    def test_positive_finally_deadline_is_not_a_zero(self):
        p = (2, 1, 0)
        self._run([p, p], (None, None, None), "1223 w2000 m q m s0.01 q m",
                  grace="not_observed", exit_ok=False, cleanup=[True], retired=False,
                  error="fixed failure")
