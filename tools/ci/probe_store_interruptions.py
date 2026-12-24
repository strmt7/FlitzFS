#!/usr/bin/env python3
"""Force-stop owned native image writers at every reported I/O boundary."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import queue
import secrets
import stat
import subprocess
import tempfile
import threading
import time

DEADLINE=time.monotonic()+180
MAX_CASES=1024
MAX_EVENTS=256
MAX_FIXTURE_BYTES=3*1024*1024


BASIC_PHASES=("basic-upgrade","basic-update","basic-compound")
BASIC_SCOPE="FLTXNS03 ordinary-file writer termination: upgrade, replacement and compound data/namespace/basic metadata; not physical power loss or mounted writes"

DENSE_PHASES=tuple("dense-"+phase for phase in BASIC_PHASES)
DENSE_SCOPE="Root-3/4096 ordinary-file writer termination: upgrade, replacement and compound data/namespace/basic metadata; not physical power loss or mounted writes"
LEGACY_PHASES=("mutation","repair","files","compact","checkpoint")
LEGACY_SCOPE="Process termination at I/O boundaries, including reverted native extent reuse, owned ordinary files; not physical power loss or mounted writes"

def validate_layout(value,dense):
    if dense:
        if type(value.get("root")) is not int or value["root"]!=3 or type(value.get("unit")) is not int or value["unit"]!=4096:
            raise RuntimeError("compact campaign actual root/failure-unit evidence missing or changed")
    elif "root" in value or "unit" in value:
        raise RuntimeError("fixed campaign cannot claim compact geometry")

def campaign_limits(partitions):
    return dict(partition_seconds=180,campaign_seconds=180*partitions,process_seconds=15,
                cases=1024,events=256,event_bytes=256,queued_events=8,fixture_bytes=MAX_FIXTURE_BYTES,
                windows_process_bytes=805306368,windows_cpu_percent=20,
                posix_address_bytes=536870912,posix_cpu_seconds=15)

def digest_valid(value):
    return isinstance(value,str) and len(value)==64 and all(c in "0123456789abcdef" for c in value)

def binary_identity(path):
    """Return the byte length and SHA-256 of the current probe executable."""
    with path.open("rb") as stream:
        before=os.fstat(stream.fileno())
        digest=hashlib.file_digest(stream,"sha256").hexdigest()
        after=os.fstat(stream.fileno())
    if before.st_size<=0 or (before.st_size,before.st_mtime_ns)!=(after.st_size,after.st_mtime_ns):
        raise RuntimeError("empty or changing interruption probe executable")
    return dict(bytes=after.st_size,sha256=digest)

def validate_binding(report):
    """Check the checkout tree and executable identity when the report records them."""
    if "probe_binding" not in report:
        return
    binding=report["probe_binding"]
    if not isinstance(binding,dict) or set(binding)!={"checkout_tree","executable"}:
        raise RuntimeError("invalid interruption probe binding")
    tree=binding["checkout_tree"]
    executable=binding["executable"]
    if (not isinstance(tree,str) or len(tree)!=40 or any(c not in "0123456789abcdef" for c in tree)
            or not isinstance(executable,dict) or set(executable)!={"bytes","sha256"}
            or type(executable["bytes"]) is not int or executable["bytes"]<=0
            or not digest_valid(executable["sha256"])):
        raise RuntimeError("invalid interruption probe binding fields")

def basic_states(events):
    acknowledgements=[event for event in events if event.get("op")=="ack"]
    if len(acknowledgements)!=2 or [event.get("generation") for event in acknowledgements]!=[4,6]:
        raise RuntimeError("basic baseline/candidate acknowledgement identities")
    states={event["generation"]:event.get("state_digest") for event in acknowledgements}
    if not all(digest_valid(value) for value in states.values()) or states[4]==states[6]:
        raise RuntimeError("basic state closure digests missing/unchanged")
    return states

def validate_basic_result(result,acknowledged,states,dense=False):
    validate_layout(result,dense)
    if any(type(result.get(key)) is not int for key in ("recovered","continued")):
        raise RuntimeError("basic recovery generation type")
    if not isinstance(states,dict) or set(states)!={4,6}:
        raise RuntimeError("basic reference closure states missing")
    recovered=result["recovered"]
    if not acknowledged<=recovered<=6 or result["continued"]<=recovered:
        raise RuntimeError("basic acknowledged generation/continuation oracle")
    if result.get("state_digest")!=states[4 if recovered==4 else 6]:
        raise RuntimeError("basic recovery is not the complete verified baseline/candidate state")
    if not digest_valid(result.get("continued_digest")) or result["continued_digest"]==result["state_digest"]:
        raise RuntimeError("basic continuation closure missing/unchanged")

def basic_expected(report):
    dense=report.get("campaign")=="dense"
    schema,scope,phases=(4,DENSE_SCOPE,DENSE_PHASES) if dense else (3,BASIC_SCOPE,BASIC_PHASES)
    validate_layout(report,dense)
    if type(report.get("schema")) is not int or report["schema"]!=schema or report.get("campaign")!=("dense" if dense else "basic") or report.get("scope")!=scope or report.get("platform")!="nt":
        raise RuntimeError("basic campaign schema/scope identity")
    parts=report.get("partitions")
    if type(parts) is not int or parts not in (1,2) or report.get("limits")!=campaign_limits(parts):
        raise RuntimeError("basic campaign resource contract changed")
    coverage=report.get("coverage")
    identities=[(policy,phase) for policy in ("raw","auto") for phase in phases]
    if not isinstance(coverage,list) or any(not isinstance(c,dict) for c in coverage) or [(c.get("policy"),c.get("phase")) for c in coverage]!=identities:
        raise RuntimeError("basic campaign omits/duplicates/relabels a required phase")
    expected=[]
    for entry in coverage:
        events=entry.get("events")
        if not isinstance(events,list) or not 2<len(events)<=MAX_EVENTS:
            raise RuntimeError("basic complete event trace absent/out of bounds")
        if any(not isinstance(event,dict) for event in events):
            raise RuntimeError("basic complete event type")
        states=basic_states(events)
        if events[0].get("op")!="ack" or events[-1].get("op")!="ack":
            raise RuntimeError("basic trace baseline/candidate ordering")
        pending=None;flushes=0;acknowledged=0
        for cut,event in enumerate(events,1):
            op=event.get("op")
            if type(event.get("event")) is not int or event["event"]!=cut or op not in ("ack","write-before","write-after","flush-before","flush-after"):
                raise RuntimeError("basic complete event identity")
            if any(type(event.get(key)) is not int or event[key]<0 for key in ("offset","bytes","generation")):
                raise RuntimeError("basic complete event field types")
            if event["offset"]+event["bytes"]>3145728 or event["bytes"]>65536:
                raise RuntimeError("basic complete event byte budget")
            fields={"event","op","offset","bytes","generation"}|(({"state_digest"}|({"root","unit"} if dense else set())) if op=="ack" else set())
            if set(event)!=fields:
                raise RuntimeError("basic event scope/fields")
            if op=="ack":
                validate_layout(event,dense)
                if pending is not None or event["offset"] or event["bytes"]:
                    raise RuntimeError("basic acknowledgement overlaps I/O")
                acknowledged=event["generation"]
            elif op.endswith("-before"):
                if pending is not None or event["generation"] or "state_digest" in event:
                    raise RuntimeError("basic nested/unverified I/O event")
                pending=(op.removesuffix("-before"),event["offset"],event["bytes"])
                if pending[0]=="flush" and (event["offset"] or event["bytes"]):
                    raise RuntimeError("basic flush trace fields")
            else:
                if pending!=(op.removesuffix("-after"),event["offset"],event["bytes"]) or event["generation"] or "state_digest" in event:
                    raise RuntimeError("basic I/O event pairing")
                if pending[0]=="flush":
                    flushes+=1
                pending=None
            expected.append((entry["policy"],entry["phase"],cut,op,acknowledged,states))
        if pending is not None or flushes!=3 or acknowledged!=6:
            raise RuntimeError("basic trace lacks complete three-barrier publication")
        completed=entry.get("completed") or {}
        if type(completed.get("acknowledged")) is not int or completed["acknowledged"]!=6 or completed.get("forced_exit") is not None:
            raise RuntimeError("basic full-trace completion oracle")
        validate_basic_result(completed,6,states,dense)
    if not 0<len(expected)<=MAX_CASES or type(report.get("planned_cases")) is not int or report["planned_cases"]!=len(expected):
        raise RuntimeError("basic complete fault inventory changed/exceeded")
    return expected

def validate_basic_report(report):
    expected=basic_expected(report)
    partition=report.get("partition");parts=report["partitions"]
    if type(partition) is not int:
        raise RuntimeError("basic unmerged partition identity")
    validate_partitions(partition,parts)
    rows=report.get("results")
    if not isinstance(rows,list) or type(report.get("cases")) is not int or report["cases"]!=len(rows):
        raise RuntimeError("basic case count differs")
    ordinals=set()
    for row in rows:
        if not isinstance(row,dict) or any(type(row.get(key)) is not int for key in ("cut","acknowledged")):
            raise RuntimeError("basic fault row types")
        ordinal=row.get("ordinal")
        if type(ordinal) is not int or ordinal not in range(partition,len(expected),parts) or ordinal in ordinals:
            raise RuntimeError("basic missing/misrouted/duplicate fault ordinal")
        policy,phase,cut,op,acknowledged,states=expected[ordinal]
        if (row.get("policy"),row.get("phase"),row.get("cut"),row.get("operation"),row.get("acknowledged"))!=(policy,phase,cut,op,acknowledged):
            raise RuntimeError("basic cut/acknowledgement differs from complete trace")
        if type(row.get("forced_exit")) is not int or row["forced_exit"]==0:
            raise RuntimeError("basic writer termination not confirmed")
        validate_basic_result(row,acknowledged,states,report["campaign"]=="dense");ordinals.add(ordinal)
    if ordinals!=set(range(partition,len(expected),parts)):
        raise RuntimeError("basic partition omits required fault points")


def new_retirements():
    return {role:{"state":"not_started"} for role in ("writer","recover")}

def retired_role(row,*,reader_required=False):
    return (isinstance(row,dict) and set(row) in ({"state","pid","returncode","reader_started","reader_retired"},
            {"state","pid","returncode","reader_started","reader_retired","kill_error"})
        and ("kill_error" not in row or isinstance(row["kill_error"],str) and bool(row["kill_error"]))
        and row["state"]=="retired" and type(row["pid"]) is int and row["pid"]>0
        and type(row["returncode"]) is int and type(row["reader_started"]) is bool
        and row["reader_retired"] is True and (row["reader_started"] or not reader_required))

def retirement_safe(records,*,complete=False):
    if not isinstance(records,dict) or set(records)!={"writer","recover"}:
        return False
    return all(retired_role(row,reader_required=complete) or
        (not complete and row=={"state":"not_started"}) for row in records.values())

def retirement_result(records,forced):
    if not retirement_safe(records,complete=True):
        raise RuntimeError("interruption child retirement unconfirmed")
    result=dict(writer_exit=records["writer"]["returncode"],
        recovery_exit=records["recover"]["returncode"],
        writer_reader_retired=records["writer"]["reader_retired"],
        recovery_reader_retired=records["recover"]["reader_retired"])
    if not complete_retirement(result,forced):
        raise RuntimeError("interruption child terminal status changed")
    return result

def complete_retirement(value,forced):
    return (isinstance(value,dict) and set(value)=={"writer_exit","recovery_exit","writer_reader_retired","recovery_reader_retired"}
        and type(value["writer_exit"]) is int and value["writer_exit"]==(0 if forced is None else forced)
        and type(value["recovery_exit"]) is int and value["recovery_exit"]==0
        and value["writer_reader_retired"] is True and value["recovery_reader_retired"] is True)

class Child:
    def __init__(self,args,receipt):
        if receipt!={"state":"not_started"}:
            raise RuntimeError("duplicate probe launch role")
        if time.monotonic()>DEADLINE:
            raise RuntimeError("overall interruption deadline")
        self.receipt=receipt
        self.process=None
        self.lines=queue.Queue(maxsize=8)
        self.error=None
        self.stop=threading.Event()
        self.thread=None
        self.reader_attempted=False
        self.reader_started=False
        self.end=time.monotonic()+15
        receipt["state"]="launch_attempted"
        try:
            self.process=subprocess.Popen(args,stdin=subprocess.PIPE,stdout=subprocess.PIPE,
                                          stderr=subprocess.STDOUT,bufsize=0)
            receipt["state"]="held"
            receipt["pid"]=self.process.pid
            if self.process.stdin is None or self.process.stdout is None:
                raise RuntimeError("probe pipe ownership")
            def reader():
                try:
                    while not self.stop.is_set():
                        line=self.process.stdout.readline(257)
                        if len(line)>256 or (line and not line.endswith(b"\n")):
                            raise RuntimeError("probe line budget")
                        while not self.stop.is_set():
                            try:
                                self.lines.put(line,timeout=0.25)
                                break
                            except queue.Full:
                                pass
                        if not line:
                            break
                except BaseException as error:
                    self.error=error
            self.thread=threading.Thread(target=reader,daemon=True)
            self.reader_attempted=True
            self.thread.start()
            self.reader_started=True
            self.context=dict(operation=args[1],policy=args[4],phase=args[5],pid=self.process.pid)
        except BaseException as error:
            if self.process is None:
                receipt.update(state="unconfirmed",error=type(error).__name__)
            else:
                self.close()
            raise

    def read(self):
        while True:
            if self.error:
                raise RuntimeError("probe output reader failed") from self.error
            remaining=min(self.end,DEADLINE)-time.monotonic()
            if remaining<=0:
                limit="overall campaign" if DEADLINE<=self.end else "individual process"
                raise TimeoutError(limit+" deadline: "+json.dumps(dict(**self.context,
                    returncode=self.process.poll(),campaign_seconds=180,process_seconds=15)))
            try:
                line=self.lines.get(timeout=min(remaining,0.25))
                break
            except queue.Empty:
                pass
        if not line:
            raise RuntimeError("probe ended before completion")
        try:
            value=json.loads(line)
        except (ValueError,UnicodeError) as error:
            raise RuntimeError("probe failed: "+line.decode("utf-8","replace")) from error
        if not isinstance(value,dict):
            raise RuntimeError("invalid probe protocol")
        return value

    def advance(self):
        self.process.stdin.write(b"c")
        self.process.stdin.flush()

    def kill(self):
        if self.process.poll() is not None:
            raise RuntimeError("probe exited before forced termination")
        self.process.kill() # SIGKILL / TerminateProcess, never a user-space exit hook.
        status=self.process.wait(timeout=5)
        if status==0:
            raise RuntimeError("forced termination returned success")
        return status

    def finish(self):
        self.process.stdin.close()
        remaining=min(self.end,DEADLINE)-time.monotonic()
        if remaining<=0:
            raise TimeoutError("probe completion deadline")
        if self.process.wait(timeout=min(5,remaining))!=0:
            raise RuntimeError("probe completion failed")

    def close(self):
        if self.receipt.get("state")!="held" or self.process is None:
            raise RuntimeError("probe custody missing or retirement repeated")
        self.receipt["state"]="retiring"
        try:
            if self.process.poll() is None:
                try:
                    self.process.kill()
                except OSError as error:
                    # A process can exit between poll and kill. Only the held
                    # handle wait and matching terminal status prove retirement.
                    self.receipt["kill_error"]=type(error).__name__
            status=self.process.wait(timeout=5) # Confirm direct exit before file cleanup or recovery.
            if type(status) is not int or self.process.poll()!=status:
                raise RuntimeError("probe process retirement unconfirmed")
            self.stop.set()
            if self.reader_attempted and not self.reader_started:
                # A failed Thread.start does not prove that no reader ran.
                raise RuntimeError("probe reader creation unconfirmed")
            if self.reader_started:
                self.thread.join(timeout=5)
                if self.thread.is_alive():
                    raise RuntimeError("probe output reader did not retire")
            for stream in (self.process.stdin,self.process.stdout):
                if stream is not None and not stream.closed:
                    stream.close()
                if stream is not None and not stream.closed:
                    raise RuntimeError("probe stream did not retire")
        except BaseException as error:
            self.receipt.update(state="unconfirmed",error=type(error).__name__)
            raise
        self.receipt.update(state="retired",returncode=status,
            reader_started=self.reader_started,reader_retired=True)


def execute(binary,root,token,policy,phase,cut,known_states=None,*,retirements):
    args=[str(binary),"write",str(root),token,policy,phase,"0"]
    child=Child(args,retirements["writer"])
    events=[]
    acknowledged=0
    generations=(6,8) if phase=="compact" else ((4,6) if phase=="files" or phase in BASIC_PHASES+DENSE_PHASES else ((2,4) if phase=="checkpoint" else (1,2)))
    source_digest=None
    forced=None
    try:
        if child.read()!={"ready":True}:
            raise RuntimeError("resource admission handshake")
        child.advance()
        while True:
            event=child.read()
            if event=={"done":True}:
                if cut is not None:
                    raise RuntimeError("requested fault point not reached")
                child.finish()
                break
            if event.get("event")!=len(events)+1 or len(events)>=MAX_EVENTS:
                raise RuntimeError("event order/budget")
            if event.get("op") not in ("ack","write-before","write-after","flush-before","flush-after"):
                raise RuntimeError("unknown event")
            events.append(event)
            if event["op"]=="ack":
                generation=event.get("generation")
                if generation not in generations or generation<acknowledged:
                    raise RuntimeError("acknowledgement oracle")
                acknowledged=generation
                if phase=="compact":
                    digest=event.get("source_digest")
                    if not isinstance(digest,str) or len(digest)!=64 or any(c not in "0123456789abcdef" for c in digest):
                        raise RuntimeError("missing source integrity oracle")
                    if source_digest is not None and digest!=source_digest:
                        raise RuntimeError("source integrity oracle changed")
                    source_digest=digest
            if event["event"]==cut:
                forced=child.kill()
                break
            child.advance()
    finally:
        child.close()
    if acknowledged not in generations:
        raise RuntimeError("no acknowledged baseline")
    recovery_args=[str(binary),"recover",str(root),token,policy,phase,str(acknowledged)]
    if phase=="compact":
        if source_digest is None:
            raise RuntimeError("missing compaction source oracle")
        recovery_args.append(source_digest)
    if not retired_role(retirements["writer"],reader_required=True):
        raise RuntimeError("writer retirement unconfirmed before recovery")
    recover=Child(recovery_args,retirements["recover"])
    try:
        if recover.read()!={"ready":True}:
            raise RuntimeError("recovery resource admission handshake")
        recover.advance()
        result=recover.read()
        expected_keys={"recovered","continued","state_digest","continued_digest"} if phase in BASIC_PHASES+DENSE_PHASES else {"recovered","continued"}
        if phase in DENSE_PHASES:
            expected_keys|={"root","unit"}
        if set(result)!=expected_keys or not acknowledged<=result["recovered"]<=generations[-1] or result["continued"]<=result["recovered"]:
            raise RuntimeError("invalid recovery/continuation result")
        if phase in BASIC_PHASES+DENSE_PHASES:
            validate_basic_result(result,acknowledged,known_states if cut is not None else basic_states(events),phase in DENSE_PHASES)
        recover.finish()
    finally:
        recover.close()
    return events,dict(acknowledged=acknowledged,forced_exit=forced,
        retirement=retirement_result(retirements,forced),**result)

def case(binary,policy,phase,cut,known_states=None,*,active_case,expected_events=None):
    root=Path(tempfile.mkdtemp(prefix="flitzfs-store-crash-")).resolve()
    token=secrets.token_hex(16)
    marker=root/".owner";sentinel=root/"unrelated.bin";image=root/"image.fltx"
    copied=root/"copy.fltx";retry=root/"retry.fltx";images=(image,copied,retry)
    expected=bytes(range(256))
    retirements=new_retirements()
    active_case["retirements"]=retirements
    try:
        with marker.open("xb") as output:
            output.write(token.encode("ascii"))
        with sentinel.open("xb") as output:
            output.write(expected)
        events,result=execute(binary,root,token,policy,phase,cut,known_states,retirements=retirements)
        if not retirement_safe(retirements,complete=True):
            raise RuntimeError("interruption child retirement unconfirmed before validation")
        if sentinel.read_bytes()!=expected or marker.read_bytes()!=token.encode("ascii"):
            raise RuntimeError("unrelated owned fixture changed")
        if sum(path.stat().st_size for path in images if path.exists())>MAX_FIXTURE_BYTES:
            raise RuntimeError("fixture physical budget")
        if expected_events is not None and events!=expected_events:
            raise RuntimeError("fault trace changed between cases")
        # A verified case can release the known files in its private parent.
        for path in (*images,sentinel,marker):
            path.unlink(missing_ok=True)
        root.rmdir()
        active_case.pop("retirements")
    except BaseException:
        active_case["retained_fixture_directory"]=str(root)
        raise
    return events,result

def file_observation(info, *, windows):
    """Same-API snapshot and a separately comparable file identity."""
    if (not stat.S_ISREG(info.st_mode) or type(info.st_ino) is not int or info.st_ino<=0
            or type(info.st_dev) is not int or info.st_dev<0):
        return None
    common=(info.st_dev,info.st_ino,info.st_size,info.st_mtime_ns)
    if windows:
        # Windows Python 3.12+ lstat has compatibility ctime=creation,
        # whereas fstat reports the handle's actual change time. Join on
        # shared file identity and creation time, not incompatible clocks.
        birth=getattr(info,"st_birthtime_ns",None)
        attributes=getattr(info,"st_file_attributes",None)
        if (type(birth) is not int or type(attributes) is not int or attributes<0
                or attributes & stat.FILE_ATTRIBUTE_REPARSE_POINT):
            return None
        common+=(birth,attributes)
    return common,info.st_ctime_ns

def same_observed_file(path_observation,handle_observation,*,windows):
    return (path_observation is not None and handle_observation is not None
            and path_observation[0]==handle_observation[0]
            and (windows or path_observation[1]==handle_observation[1]))

def read_stable_file(path,cap,*,allow_empty,label,budget_error):
    windows=os.name=="nt"
    selected=path.lstat()
    path_before=file_observation(selected,windows=windows)
    if path_before is None or not (0 if allow_empty else 1)<=selected.st_size<=cap:
        raise RuntimeError(budget_error)
    with path.open("rb") as stream:
        before=os.fstat(stream.fileno())
        handle_before=file_observation(before,windows=windows)
        if not same_observed_file(path_before,handle_before,windows=windows):
            raise RuntimeError(label+" changed before read")
        data=stream.read(cap+1)
        if len(data)!=before.st_size or len(data)>cap or stream.read(1):
            raise RuntimeError(label+" changed during read or exceeded byte budget")
        # Keep each API's full metadata, including its own ctime, and retain
        # the same open descriptor while rechecking the no-reparse path.
        handle_after=file_observation(os.fstat(stream.fileno()),windows=windows)
        path_after=file_observation(path.lstat(),windows=windows)
        if (handle_after!=handle_before or path_after!=path_before
                or not same_observed_file(path_after,handle_after,windows=windows)
                or file_observation(os.fstat(stream.fileno()),windows=windows)!=handle_before):
            raise RuntimeError(label+" changed during read")
    if file_observation(path.lstat(),windows=windows)!=path_before:
        raise RuntimeError(label+" changed after read")
    return data

def capture_failure(root,destination):
    remaining=MAX_FIXTURE_BYTES+256
    contents={}
    for name in ("image.fltx","copy.fltx","retry.fltx","unrelated.bin"):
        path=root/name
        if path.is_symlink():
            raise RuntimeError("linked interruption witness")
        if not path.exists():
            continue
        data=read_stable_file(path,remaining,allow_empty=True,label="interruption witness",
            budget_error="interruption witness exceeds fixture budget/type")
        contents[name]=data
        remaining-=len(data)
    destination.mkdir(mode=0o700)
    files=[]
    for name,data in contents.items():
        path=destination/name
        with path.open("xb") as output:
            output.write(data)
        with path.open("rb") as staged:
            if staged.read(len(data)+1)!=data:
                raise RuntimeError("interruption witness capture readback mismatch")
        files.append(dict(name=name,bytes=len(data),sha256=hashlib.sha256(data).hexdigest()))
    return dict(directory=destination.name,files=files)

def validate_partitions(partition,partitions):
    if type(partition) is not int or type(partitions) is not int or partitions not in (1,2,4) or not 0<=partition<partitions:
        raise RuntimeError("partition bounds: one full campaign or two/four disjoint partitions required")

def four_legacy_expected(report):
    if (type(report.get("schema")) is not int or report["schema"]!=2 or report.get("campaign") is not None
            or report.get("scope")!=LEGACY_SCOPE or report.get("platform")!="nt"
            or type(report.get("partitions")) is not int or report["partitions"]!=4
            or not isinstance(report.get("limits"),dict) or report["limits"]!=campaign_limits(4)
            or any(type(value) is not int for value in report["limits"].values()) or "probe_binding" not in report
            or "root" in report or "unit" in report
            or not isinstance(report.get("commit"),str) or len(report["commit"])!=40
            or any(c not in "0123456789abcdef" for c in report["commit"])):
        raise RuntimeError("four-shard legacy campaign identity/limits")
    validate_binding(report)
    identities=[(policy,phase) for policy in ("raw","auto") for phase in LEGACY_PHASES]
    coverage=report.get("coverage")
    if not isinstance(coverage,list) or any(not isinstance(c,dict) for c in coverage) or [(c.get("policy"),c.get("phase")) for c in coverage]!=identities:
        raise RuntimeError("four-shard legacy campaign omits/duplicates/relabels a required phase")
    expected=[]
    for entry in coverage:
        policy=entry["policy"];phase=entry["phase"]
        low,high=(6,8) if phase=="compact" else (4,6) if phase=="files" else (2,4) if phase=="checkpoint" else (1,2)
        events=entry.get("events")
        if (not isinstance(events,list) or not 2<len(events)<=MAX_EVENTS or any(not isinstance(e,dict) for e in events)
                or events[0].get("op")!="ack" or events[-1].get("op")!="ack"):
            raise RuntimeError("four-shard legacy trace bounds/order")
        pending=None;acknowledged=0;acks=[];source_digest=None;io_kinds=set()
        for cut,event in enumerate(events,1):
            op=event.get("op")
            fields={"event","op","offset","bytes","generation"}|({"source_digest"} if phase=="compact" and op=="ack" else set())
            if (set(event)!=fields or event["event"]!=cut
                    or any(type(event[k]) is not int or not 0<=event[k]<=2**64-1 for k in ("event","offset","bytes","generation"))
                    or event["offset"]+event["bytes"]>MAX_FIXTURE_BYTES
                    or op not in ("ack","write-before","write-after","flush-before","flush-after")):
                raise RuntimeError("four-shard legacy event shape")
            if op=="ack":
                if pending is not None or event["offset"] or event["bytes"]:
                    raise RuntimeError("four-shard legacy acknowledgement overlaps I/O")
                acknowledged=event["generation"];acks.append(acknowledged)
                if phase=="compact":
                    digest=event["source_digest"]
                    if not digest_valid(digest) or (source_digest is not None and source_digest!=digest):
                        raise RuntimeError("four-shard legacy compaction source changed")
                    source_digest=digest
            elif op.endswith("-before"):
                if pending is not None or event["generation"]:
                    raise RuntimeError("four-shard legacy nested I/O")
                pending=(op.removesuffix("-before"),event["offset"],event["bytes"])
                if pending[0]=="flush" and (event["offset"] or event["bytes"]):
                    raise RuntimeError("four-shard legacy flush fields")
            else:
                if pending!=(op.removesuffix("-after"),event["offset"],event["bytes"]) or event["generation"]:
                    raise RuntimeError("four-shard legacy I/O pair")
                io_kinds.add(pending[0]);pending=None
            expected.append((policy,phase,cut,op,acknowledged,high))
        if pending is not None or acks!=[low,high] or io_kinds!={"write","flush"}:
            raise RuntimeError("four-shard legacy incomplete acknowledgement/I/O trace")
        full=entry.get("completed")
        if not four_legacy_result(full,high,high,complete=True):
            raise RuntimeError("four-shard legacy full trace recovery/retirement")
    if not 0<len(expected)<=MAX_CASES or type(report.get("planned_cases")) is not int or report["planned_cases"]!=len(expected):
        raise RuntimeError("four-shard legacy total fault inventory")
    return expected

def four_legacy_result(row,acknowledged,high,*,complete=False):
    fields={"acknowledged","recovered","continued","forced_exit","retirement"}
    if not complete:
        fields|={"ordinal","policy","phase","cut","operation"}
    if not isinstance(row,dict) or set(row)!=fields or any(type(row.get(k)) is not int for k in ("acknowledged","recovered","continued")):
        return False
    forced=row.get("forced_exit")
    return (row["acknowledged"]==acknowledged and acknowledged<=row["recovered"]<=high
        and row["continued"]>row["recovered"]
        and ("forced_exit" in row and forced is None if complete else type(forced) is int and forced!=0)
        and complete_retirement(row.get("retirement"),forced))

def validate_four_legacy_report(report):
    expected=four_legacy_expected(report)
    partition=report.get("partition")
    validate_partitions(partition,4)
    rows=report.get("results")
    elapsed=report.get("elapsed_seconds")
    if (report.get("complete") is not True or not isinstance(rows,list) or type(report.get("cases")) is not int
            or report["cases"]!=len(rows) or type(elapsed) not in (int,float) or not 0<=elapsed<=180):
        raise RuntimeError("four-shard legacy incomplete case count")
    actual=set()
    for row in rows:
        ordinal=row.get("ordinal") if isinstance(row,dict) else None
        if type(ordinal) is not int or ordinal not in range(partition,len(expected),4) or ordinal in actual:
            raise RuntimeError("four-shard legacy wrong/duplicate ordinal")
        policy,phase,cut,op,acknowledged,high=expected[ordinal]
        if (type(row.get("cut")) is not int or (row.get("policy"),row.get("phase"),row["cut"],row.get("operation"))!=(policy,phase,cut,op)
                or not four_legacy_result(row,acknowledged,high)):
            raise RuntimeError("four-shard legacy fault identity/recovery/retirement")
        actual.add(ordinal)
    if actual!=set(range(partition,len(expected),4)):
        raise RuntimeError("four-shard legacy missing fault point")

def merge_reports(reports):
    if len(reports) not in (2,4) or any(not isinstance(report,dict) for report in reports):
        raise RuntimeError("exactly two or four bounded Windows campaign reports required")
    parts=len(reports)
    first=reports[0]
    if first.get("platform")!="nt" or type(first.get("partitions")) is not int or first["partitions"]!=parts:
        raise RuntimeError("partition merge requires matching Windows reports")
    shared=("schema","commit","platform","partitions","planned_cases","coverage","scope","limits","campaign","root","unit",
            "probe_binding")
    if type(first.get("schema")) is not int or first["schema"] not in (2,3,4) or not first.get("commit") or first.get("complete") is not True:
        raise RuntimeError("incomplete or invalid partition report")
    for report in reports:
        validate_binding(report)
        if any(report.get(key)!=first.get(key) for key in shared) or report.get("complete") is not True:
            raise RuntimeError("partition identities/coverage/limits differ or are incomplete")
    if parts==4:
        for report in reports:
            validate_four_legacy_report(report)
    elif first["schema"] in (3,4):
        for report in reports:
            if report.get("complete") is not True:
                raise RuntimeError("basic complete flag type")
            validate_basic_report(report)
    elif first.get("campaign") is not None:
        raise RuntimeError("schema-2 report cannot claim another campaign")
    if any(type(report.get("partition")) is not int for report in reports) or {report["partition"] for report in reports}!=set(range(parts)):
        raise RuntimeError("missing or repeated campaign partition")
    expected=[]
    for coverage in first["coverage"]:
        for cut,event in enumerate(coverage["events"],1):
            expected.append((coverage["policy"],coverage["phase"],cut,event["op"]))
    if not 0<len(expected)<=MAX_CASES or len(expected)!=first["planned_cases"]:
        raise RuntimeError("partition planned coverage exceeds budget or changed")
    result={}
    for report in reports:
        if report.get("cases")!=len(report["results"]):
            raise RuntimeError("partition result count differs")
        for row in report["results"]:
            ordinal=row.get("ordinal")
            if type(ordinal) is not int or not 0<=ordinal<len(expected) or ordinal in result or ordinal%parts!=report["partition"]:
                raise RuntimeError("overlapping/misrouted/missing fault case")
            if (row["policy"],row["phase"],row["cut"],row["operation"])!=expected[ordinal]:
                raise RuntimeError("partition fault identity differs from complete trace")
            if row.get("forced_exit") in (None,0) or not row["acknowledged"]<=row["recovered"]<row["continued"]:
                raise RuntimeError("partition recovery oracle failed")
            result[ordinal]=row
    if set(result)!=set(range(len(expected))):
        raise RuntimeError("partition union omits fault points")
    merged=dict(first)
    merged.update(partition=None,cases=len(result),results=[result[i] for i in range(len(expected))],
                  partition_elapsed_seconds=[r["elapsed_seconds"] for r in reports],
                  elapsed_seconds=sum(r["elapsed_seconds"] for r in reports))
    return merged

def read_bounded_report(path):
    cap=4*1024*1024
    data=read_stable_file(path,cap,allow_empty=False,label="partition report",
        budget_error="partition report file budget/type")
    def unique(entries):
        result={}
        for key,value in entries:
            if key in result:
                raise RuntimeError("duplicate partition report field")
            result[key]=value
        return result
    return json.loads(data.decode("utf-8"),object_pairs_hook=unique)

def failure_label(error):
    if isinstance(error,subprocess.TimeoutExpired):
        # Popen.wait can include the private fixture admission token in cmd.
        return "TimeoutExpired: probe wait exceeded deadline"
    return type(error).__name__+": "+str(error)

def main():
    parser=argparse.ArgumentParser()
    parser.add_argument("--output",type=Path,required=True)
    parser.add_argument("--build",type=Path,default=Path("build-store-crash"))
    parser.add_argument("--partition",type=int,default=0)
    parser.add_argument("--partitions",type=int,default=1)
    parser.add_argument("--merge",type=Path,nargs="+")
    parser.add_argument("--campaign",choices=("legacy","basic","dense"),default="legacy")
    parser.add_argument("--capture-failed-fixture",action="store_true",
                        help="Copy bounded synthetic witnesses beside an incomplete report")
    args=parser.parse_args()
    if args.merge:
        if len(args.merge) not in (2,4):
            raise RuntimeError("bounded merge requires exactly two or four paths")
        reports=[]
        for path in args.merge:
            reports.append(read_bounded_report(path))
        report=merge_reports(reports)
        with args.output.open("x",encoding="utf-8") as output:
            json.dump(report,output,indent=2);output.write("\n")
        summary=dict(commit=report["commit"],platform=report["platform"],cases=report["cases"],
            partitions=report["partitions"],outcome="complete disjoint union; every acknowledged byte recovered and continued")
        if "probe_binding" in report:
            summary["probe_binding"]=report["probe_binding"]
        if "campaign" in report:
            summary["campaign"]=report["campaign"]
        print(json.dumps(summary))
        return
    validate_partitions(args.partition,args.partitions)
    if args.campaign in ("basic","dense") and os.name!="nt":
        raise RuntimeError("basic process campaign requires its Windows process-tree harness")
    if args.partitions==4 and args.campaign!="legacy":
        raise RuntimeError("four-shard partitioning is limited to the legacy campaign")
    if args.partitions!=1 and os.name!="nt":
        raise RuntimeError("split campaign requires its Windows process-tree harness")
    binary=(args.build/("Release" if os.name=="nt" else "")/
            ("flitzfs_store_crash_probe.exe" if os.name=="nt" else "flitzfs_store_crash_probe")).resolve()
    root=Path(__file__).resolve().parents[2]
    checkout=["git","-C",str(root),"rev-parse","HEAD","HEAD^{tree}"]
    head,tree=subprocess.run(checkout,check=True,capture_output=True,text=True,timeout=5).stdout.split()
    rows=[];coverage=[]
    report=dict(schema=2,commit=head,platform=os.name,cases=0,coverage=coverage,results=rows,complete=False,
        partition=args.partition,partitions=args.partitions,planned_cases=0,
        scope=LEGACY_SCOPE,
        limits=campaign_limits(args.partitions))
    if args.campaign=="basic":
        report.update(schema=3,campaign="basic",scope=BASIC_SCOPE)
    if args.campaign=="dense":
        report.update(schema=4,campaign="dense",scope=DENSE_SCOPE,root=3,unit=4096)
    started=time.monotonic()
    try:
        executable=binary_identity(binary)
        report["probe_binding"]=dict(checkout_tree=tree,executable=executable)
        validate_binding(report)
        ordinal=0
        for policy in ("raw","auto"):
            for phase in (DENSE_PHASES if args.campaign=="dense" else BASIC_PHASES if args.campaign=="basic" else LEGACY_PHASES):
                report["active_case"]=dict(policy=policy,phase=phase,cut=None)
                events,result=case(binary,policy,phase,None,active_case=report["active_case"])
                coverage.append(dict(policy=policy,phase=phase,events=events,completed=result))
                states=basic_states(events) if args.campaign in ("basic","dense") else None
                for cut in range(1,len(events)+1):
                    if ordinal>=MAX_CASES:
                        raise RuntimeError("aggregate fault case budget")
                    current=ordinal;ordinal+=1
                    if current%args.partitions!=args.partition:
                        continue
                    report["active_case"]=dict(policy=policy,phase=phase,cut=cut,ordinal=current)
                    observed,result=case(binary,policy,phase,cut,states,active_case=report["active_case"],
                                         expected_events=events[:cut])
                    rows.append(dict(policy=policy,phase=phase,cut=cut,ordinal=current,
                                     operation=observed[-1]["op"],**result))
        report["planned_cases"]=ordinal
        if len(rows)!=len(range(args.partition,ordinal,args.partitions)):
            raise RuntimeError("fault partition coverage incomplete")
        report["cases"]=len(rows)
        if args.campaign in ("basic","dense"):
            validate_basic_report(report)
        report.pop("active_case",None)
        if binary_identity(binary)!=executable:
            raise RuntimeError("interruption probe executable changed during the campaign")
        if subprocess.run(checkout,check=True,capture_output=True,text=True,timeout=5).stdout.split()!=[head,tree]:
            raise RuntimeError("checkout changed during the interruption campaign")
        if time.monotonic()>DEADLINE:
            raise TimeoutError("overall interruption deadline before complete report")
        report["complete"]=True
        if args.partitions==4:
            report["elapsed_seconds"]=round(time.monotonic()-started,3)
            validate_four_legacy_report(report)
    except BaseException as error:
        report["complete"]=False
        report["error"]=failure_label(error)
        if isinstance(error.__context__,(TimeoutError,subprocess.TimeoutExpired)):
            # Preserve the actual primary deadline even if finally/close fails.
            report["prior_error"]=failure_label(error.__context__)
        retained=report.get("active_case",{}).get("retained_fixture_directory")
        if args.capture_failed_fixture and retained is not None:
            if not retirement_safe(report["active_case"].get("retirements")):
                report["failure_fixture_error"]="direct child retirement unconfirmed; original fixture retained without capture"
            else:
                try:
                    report["failure_fixture"]=capture_failure(Path(retained),args.output.with_suffix(".fixture"))
                except (OSError,RuntimeError) as capture_error:
                    report["failure_fixture_error"]=str(capture_error)
        raise
    finally:
        report["cases"]=len(rows)
        report["elapsed_seconds"]=round(time.monotonic()-started,3)
        with args.output.open("x",encoding="utf-8") as output:
            json.dump(report,output,indent=2);output.write("\n")
        print(json.dumps({key:report.get(key) for key in
            ("commit","platform","campaign","cases","planned_cases","partition","partitions","complete",
             "elapsed_seconds","probe_binding","active_case","error","prior_error")}),flush=True)

if __name__=="__main__":
    main()
