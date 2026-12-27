"""Original synthetic direct-child lifecycle controls (no child or OS action)."""

import contextlib
import os
import select
import signal
import types
import unittest
from unittest import mock

from tools.ci import flitz_unreaped_direct_child as m


class FakeChild:
    def __init__(self, trace, rc=0):
        self.trace = trace
        self.pid = 14
        self.returncode = None
        self.rc = rc

    def wait(self, *, timeout):
        self.trace.append(("reap", timeout))
        self.returncode = self.rc
        return self.rc


class FakePoll:
    def __init__(self, trace, event):
        self.trace, self.event = trace, event

    def register(self, fd, mask):
        self.trace.append(("register", fd, mask))

    def poll(self, timeout):
        self.trace.append(("poll", timeout))
        return self.event


@contextlib.contextmanager
def synthetic(
    *,
    status=0,
    rc=0,
    signal_code=None,
    identity=14,
    event=None,
    close_error=False,
    clock=None,
    default=True,
    threads=1,
    main=True,
    task_names=("100",),
    pidfd_value=25,
):
    trace = []
    child = FakeChild(trace, rc)
    event = [(25, select.POLLIN)] if event is None else event
    observed = types.SimpleNamespace(
        si_pid=identity, si_code=os.CLD_EXITED if signal_code is None else signal_code, si_status=status
    )

    def opened(pid, flags):
        trace.append(("pidfd", pid, flags))
        return pidfd_value

    def waitid(kind, fd, flags):
        trace.append(("waitid", kind, fd, flags))
        return observed

    def closed(fd):
        trace.append(("close", fd))
        if close_error:
            raise OSError("synthetic close")

    @contextlib.contextmanager
    def tasks(path):
        if path != "/proc/self/task":
            raise ValueError("synthetic unexpected task path")
        yield (types.SimpleNamespace(name=name) for name in task_names)

    times = iter(clock) if clock is not None else None

    def now():
        return next(times, 99.0) if times is not None else 1.0

    with (
        mock.patch.object(m, "_UNRETIRED", None),
        mock.patch.object(m, "_BLOCKED", False),
        mock.patch.object(m.sys, "platform", "linux"),
        mock.patch.object(m.subprocess, "Popen", FakeChild),
        mock.patch.object(m.signal, "getsignal", return_value=signal.SIG_DFL if default else signal.SIG_IGN),
        mock.patch.object(m.threading, "active_count", return_value=threads),
        mock.patch.object(m.threading, "current_thread", return_value=m.threading.main_thread() if main else object()),
        mock.patch.object(m.os, "getpid", return_value=100),
        mock.patch.object(m.os, "scandir", side_effect=tasks),
        mock.patch.object(m.time, "monotonic", side_effect=now),
        mock.patch.object(m.os, "pidfd_open", side_effect=opened),
        mock.patch.object(m.os, "waitid", side_effect=waitid),
        mock.patch.object(m.os, "close", side_effect=closed),
        mock.patch.object(m.select, "poll", return_value=FakePoll(trace, event)),
    ):
        yield trace, child


class TestKnownDirectChild(unittest.TestCase):
    def assert_hold(self, reason, **kwargs):
        with synthetic(**kwargs) as (trace, child):
            with self.assertRaisesRegex(m.DirectHold, "^" + reason + "$"):
                m.wait_natural(child, 10.0)
            self.assertIs(m._UNRETIRED, child)
            with self.assertRaisesRegex(m.DirectHold, "^DIRECT_SCOPE$"):
                m.before_launch()
            self.assertLessEqual(len([x for x in trace if x[0] == "close"]), 1)
            return trace

    def test_exact_unreaped_wait_then_one_known_reap(self):
        for rc in (0, 7):
            with self.subTest(rc=rc), synthetic(status=rc, rc=rc) as (trace, child):
                m.before_launch()
                actual, evidence = m.wait_natural(child, 10.0)
                self.assertEqual(actual, rc)
                self.assertEqual(
                    evidence, {"pidfdObservation": True, "knownDirectClose": True, "descendants": "UNASSESSED"}
                )
                self.assertEqual([x[0] for x in trace], ["pidfd", "register", "poll", "waitid", "reap", "close"])
                self.assertEqual(trace[3], ("waitid", os.P_PIDFD, 25, os.WEXITED | os.WNOWAIT | os.WNOHANG))
                self.assertIsNone(m._UNRETIRED)
                self.assertFalse(m._BLOCKED)

    def test_wrong_event_no_reap_and_one_pidfd_close(self):
        trace = self.assert_hold("DIRECT_PIDFD_EVENT", event=[(25, select.POLLHUP)])
        self.assertEqual([x[0] for x in trace], ["pidfd", "register", "poll", "close"])

    def test_wrong_direct_identity_or_signal_no_reap(self):
        for kw in ({"identity": 15}, {"signal_code": os.CLD_KILLED}):
            with self.subTest(kw=kw):
                trace = self.assert_hold("DIRECT_TERMINAL", **kw)
                self.assertNotIn("reap", [x[0] for x in trace])
                self.assertEqual(trace[-1], ("close", 25))

    def test_reap_relation_failure_retains_original(self):
        trace = self.assert_hold("DIRECT_REAP_RELATION", status=0, rc=7)
        self.assertEqual([x[0] for x in trace].count("reap"), 1)
        self.assertEqual(trace[-1], ("close", 25))

    def test_timeout_prior_to_terminal_no_reap(self):
        trace = self.assert_hold("DIRECT_DEADLINE", clock=[1.0, 11.0])
        self.assertEqual([x[0] for x in trace], ["pidfd", "register", "close"])

    def test_post_reap_deadline_and_post_close_deadline_hold(self):
        for times in ([1.0, 1.0, 1.0, 11.0], [1.0, 1.0, 1.0, 1.0, 11.0]):
            with self.subTest(times=times):
                trace = self.assert_hold("DIRECT_DEADLINE", clock=times)
                self.assertEqual([x[0] for x in trace].count("reap"), 1)
                self.assertEqual(trace[-1], ("close", 25))

    def test_close_failure_no_retry_or_successor(self):
        with synthetic(close_error=True) as (trace, child):
            with self.assertRaises(OSError):
                m.wait_natural(child, 10.0)
            self.assertIs(m._UNRETIRED, child)
            self.assertEqual([x[0] for x in trace].count("close"), 1)
            with self.assertRaisesRegex(m.DirectHold, "^DIRECT_SCOPE$"):
                m.before_launch()

    def test_invalid_pidfd_is_not_a_known_close_owner(self):
        for value in (None, -1, True):
            with self.subTest(value=value):
                trace = self.assert_hold("DIRECT_PIDFD", pidfd_value=value)
                self.assertEqual([x[0] for x in trace], ["pidfd"])

    def test_scope_and_non_original_already_reaped(self):
        for kw in (
            {"default": False},
            {"threads": 2},
            {"main": False},
            {"task_names": ("100", "101")},
            {"task_names": ("101",)},
            {"task_names": ()},
        ):
            with self.subTest(kw=kw), synthetic(**kw) as (trace, child):
                with self.assertRaisesRegex(m.DirectHold, "^DIRECT_SCOPE$"):
                    m.before_launch()
                self.assertEqual(trace, [])
                self.assertIsNone(child.returncode)
                # If the caller already launched despite the changed scope,
                # retain that exact object and do not probe its PID.
                with self.assertRaisesRegex(m.DirectHold, "^DIRECT_SCOPE$"):
                    m.wait_natural(child, 10.0)
                self.assertIs(m._UNRETIRED, child)
                self.assertTrue(m._BLOCKED)
                self.assertEqual(trace, [])
        with synthetic() as (trace, child):
            child.returncode = 0
            with self.assertRaisesRegex(m.DirectHold, "^DIRECT_ORIGINAL_CHILD$"):
                m.wait_natural(child, 10.0)
            self.assertIs(m._UNRETIRED, child)
            self.assertEqual(trace, [])


if __name__ == "__main__":
    unittest.main()
