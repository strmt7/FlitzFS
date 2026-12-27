"""Original fixed direct-child terminal observation, no launcher or signal.

The caller alone admits the executable, argv, hosted scope, resources and
stream ownership. This helper binds an already launched, unreaped direct
Popen child before any wait/poll/reap. It never asserts group/descendant
absence or retries retirement. Unknown ownership stops the whole actor.
"""

import math
import os
import select
import signal
import subprocess
import sys
import threading
import time

MAX_SECONDS = 240.0
_UNRETIRED = None
_BLOCKED = False


class DirectHold(ValueError):
    """Finite private actor refusal, never a successful retirement."""


def need(ok, reason):
    if not ok:
        raise DirectHold(reason)


def runtime_scope():
    need(
        sys.platform == "linux"
        and signal.getsignal(signal.SIGCHLD) == signal.SIG_DFL
        and threading.active_count() == 1
        and threading.current_thread() is threading.main_thread(),
        "DIRECT_SCOPE",
    )
    # Python's count alone cannot exclude native threads. Observe this
    # process's exact current task roster, not any other process or group.
    names = []
    with os.scandir("/proc/self/task") as entries:
        for entry in entries:
            names.append(entry.name)
            if len(names) > 1:
                break
    pid = os.getpid()
    need(type(pid) is int and pid > 0 and names == [str(pid)], "DIRECT_SCOPE")


def before_launch():
    """Must also be called immediately before the caller's sole Popen."""
    need(not _BLOCKED and _UNRETIRED is None, "DIRECT_SCOPE")
    runtime_scope()


def remaining(until):
    value = until - time.monotonic()
    need(value > 0, "DIRECT_DEADLINE")
    return value


def wait_natural(proc, until):
    """One bounded pidfd/WNOWAIT observation, one exact terminal reap.

    On any refusal the original process object remains retained in this
    live actor. No poll/wait/reap/signal successor, no raw stream read and
    no retry are authorized. The caller must stop the disposable job.
    """
    global _BLOCKED, _UNRETIRED
    need(not _BLOCKED and _UNRETIRED is None, "DIRECT_SCOPE")
    # Retain before repeating runtime scope, even when scope changed after
    # the caller's launch. No implicit destructor poll on that refusal.
    _BLOCKED = True
    _UNRETIRED = proc
    runtime_scope()
    need(
        type(proc) is subprocess.Popen and type(proc.pid) is int and proc.pid > 0 and proc.returncode is None,
        "DIRECT_ORIGINAL_CHILD",
    )
    need(type(until) in (int, float) and math.isfinite(until), "DIRECT_DEADLINE")
    need(remaining(until) <= MAX_SECONDS, "DIRECT_DEADLINE")
    pidfd = os.pidfd_open(proc.pid, 0)
    need(type(pidfd) is int and pidfd >= 0, "DIRECT_PIDFD")
    # Only the exact validated owned descriptor reaches the close scope.
    # One close attempt even when terminal observation/reap fails.
    try:
        poll = select.poll()
        poll.register(pidfd, select.POLLIN)
        observed = None
        while observed is None:
            wait = remaining(until)
            events = poll.poll(max(1, min(1000, int(wait * 1000))))
            if not events:
                continue
            need(
                len(events) == 1 and events[0][0] == pidfd and events[0][1] == select.POLLIN,
                "DIRECT_PIDFD_EVENT",
            )
            observed = os.waitid(os.P_PIDFD, pidfd, os.WEXITED | os.WNOWAIT | os.WNOHANG)
        need(
            type(observed.si_pid) is int
            and observed.si_pid == proc.pid
            and observed.si_code == os.CLD_EXITED
            and type(observed.si_status) is int
            and 0 <= observed.si_status <= 255,
            "DIRECT_TERMINAL",
        )
        # No Popen poll, no post-reap PID/group probe, no group signal.
        rc = proc.wait(timeout=min(2.0, remaining(until)))
        need(type(rc) is int and rc == observed.si_status, "DIRECT_REAP_RELATION")
        remaining(until)
    finally:
        os.close(pidfd)
    remaining(until)
    _UNRETIRED = None
    _BLOCKED = False
    return rc, {
        "pidfdObservation": True,
        "knownDirectClose": True,
        "descendants": "UNASSESSED",
    }
