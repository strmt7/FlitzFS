#!/usr/bin/env python3
"""Resource-contained Linux CocoIndex routing; never a product-runtime dependency.

Windows local routing uses tools/dev/semantic_search.py. Execution location does
not replace source/provider identity or actual process-tree resource admission.
"""
import argparse
import datetime
import hashlib
from html.parser import HTMLParser
import json
import math
import os
from pathlib import Path, PurePosixPath
import platform
import re
import shutil
import stat
import subprocess
import sys
import time
import urllib.parse
import urllib.request
import venv
import zipfile

MIB=1024**2
GIB=1024**3
PROVIDER_LOCK=json.loads((Path(__file__).resolve().parents[1]/"cocoindex-code-lock.json").read_text(encoding="utf-8"))
VERSION=PROVIDER_LOCK["version"]
SOURCE_COMMIT=PROVIDER_LOCK["source_commit"]
WHEEL_URL=PROVIDER_LOCK["wheel"]["url"]
WHEEL_SHA=PROVIDER_LOCK["wheel"]["sha256"]
WHEEL_BYTES=PROVIDER_LOCK["wheel"]["bytes"]
MODEL="Snowflake/snowflake-arctic-embed-xs"
MAX_PROVIDER_CPUS=2
CORE_VERSION="1.4.1"
CORE_WHEEL_SHA="cc76799313d2497cca2a653bbe40c8c1f2c024137f60f5ddabe751cab5c0faf3"
# Exact core 1.4.1 documents this per-app concurrency limit. Keep the CPU
# affinity/CPython count separate from requested numerical-library worker caps.
PROVIDER_THREAD_ENV={name:"1" for name in (
    "OMP_NUM_THREADS","MKL_NUM_THREADS","OPENBLAS_NUM_THREADS","NUMEXPR_NUM_THREADS",
    "TOKIO_WORKER_THREADS","COCOINDEX_MAX_INFLIGHT_COMPONENTS",
)}
# The official provider supports an externally supervised daemon. Set the
# documented Torch intra/inter-op limits before any provider/model work.
DAEMON_BOOTSTRAP = r"""
import json,os,sys
from pathlib import Path
names=('OMP_NUM_THREADS','MKL_NUM_THREADS','OPENBLAS_NUM_THREADS','NUMEXPR_NUM_THREADS',
    'TOKIO_WORKER_THREADS','COCOINDEX_MAX_INFLIGHT_COMPONENTS')
requested_limits={name:os.environ.get(name) for name in names}
if requested_limits != dict.fromkeys(names,'1'):
    raise RuntimeError('semantic daemon requested resource limits differ')
import torch
torch.set_num_threads(1)
torch.set_num_interop_threads(1)
receipt=dict(pid=os.getpid(),threads=torch.get_num_threads(),interop_threads=torch.get_num_interop_threads(),
    affinity=sorted(os.sched_getaffinity(0)),torch=torch.__version__,
    cpu_only=torch.version.cuda is None and getattr(torch.version,'hip',None) is None,
    requested_limits=requested_limits)
if receipt['threads'] != 1 or receipt['interop_threads'] != 1 or not receipt['cpu_only']:
    raise RuntimeError('semantic daemon CPU thread admission differs')
path=Path(sys.argv[1]);temporary=path.with_suffix('.tmp')
with temporary.open('x',encoding='utf-8') as output:
    json.dump(receipt,output)
os.replace(temporary,path)
from cocoindex_code.daemon import run_daemon
run_daemon()
"""

class SemanticCommandFailure(RuntimeError):
    """A completed nonzero subprocess, with its native receipt already retained."""

QUERIES=(
    "native filesystem inode namespace sparse extent mutation commit and metadata encoding",
    "transactional object store record integrity replicated checkpoints and durable publication",
    "GPU worker supervision CPU fallback recovery configuration and runtime failure",
    "compression codec selection allocation budget stored decoded digest and decompression",
    "compacted copy source preservation destination identity and safe reclamation",
    "Windows WinFsp native image read-only projection callback mount session persistent inode and source lifetime",
    "trusted HIP worker bundle file digest DLL module loading signature and system directory",
    "supervised writable mount crash child timeout cancellation and confirmed exact process exit",
)
MAINTENANCE_QUERIES=(
    "adaptive idle recompression maintenance controller workload observation learned compression policy and bounded quiet opportunities",
    "background maintenance resource headroom low priority incremental recompression sampling budget and duplicate attempt suppression",
)
HIPCOMP_REPOSITORY="ROCm/hipCOMP-core"
HIPCOMP_COMMIT="03df9f7369211ee15d370817165224c73fdc9a46"
HIPCOMP_QUERIES=(
    "batched LZ4 compression scratch size output capacity asynchronous stream completion and status",
    "portable GPU warp cooperative compression and CPU decoding chunk framing",
)
DOCUMENTATION_QUERIES=(
    "end-user installation graphical usage troubleshooting documentation index",
    "developer build test component canonical guide contribution documentation",
    "documentation ownership specifications benchmark evidence security release research and historical records",
)
FLITZZIP_REPOSITORY="strmt7/FlitzZip"
FLITZZIP_COMMIT="dc1a5f0582b95bb389d658d9caef6f973e8b94fe"
QUERY_GROUPS={"filesystem":QUERIES,"maintenance":MAINTENANCE_QUERIES,"hipcomp":HIPCOMP_QUERIES,
    "filesystem-smoke":QUERIES,"documentation":DOCUMENTATION_QUERIES,
    "flitzzip-documentation":DOCUMENTATION_QUERIES}
FILESYSTEM_SMOKE_PATHS=frozenset({
    "CMakeLists.txt",
    "include/flitzfs/native_filesystem.hpp", "include/flitzfs/native_volume_file.hpp",
    "include/flitzfs/object_store.hpp", "include/flitzfs/optimization_state.hpp",
    "src/native_filesystem.cpp", "src/native_indexed_volume.cpp", "src/native_session.cpp",
    "src/native_volume_file.cpp", "src/object_store.cpp", "src/paged_store.cpp",
    "src/protected_stripe_image.cpp", "src/store_codec.cpp", "src/volume_head.cpp",
    "src/windows/bounded_process.cpp", "src/windows/gpu_lz4_worker_controller.cpp",
    "src/windows/gpu_lz4_worker_controller.hpp", "src/windows/gpu_match_worker_controller.hpp",
    "src/windows/hip_decode_worker.cpp", "src/windows/hip_module_verification.cpp",
    "src/windows/hip_route_discovery.cpp", "src/windows/hip_worker_main.cpp",
    "src/windows/winfsp_controller.cpp", "src/windows/winfsp_native.cpp", "src/windows/winfsp_native.hpp",
    "src/windows/winfsp_session.cpp", "src/windows/winfsp_session.hpp",
    "tools/ci/hosted_research.py", "tools/ci/hosted_semantic.py",
    "tools/ci/retirement_reference.py", "tools/ci/test_windows_write_probe.py",
})
HIPCOMP_NOTICES=(
    ("LICENSE","upstream-hipcomp-LICENSE.txt","74e309b2672c84f53290161efaa80b59c068ddaca84842cb5e02f1d34eae29ef"),
    ("CMakeLists.txt","upstream-hipcomp-CMakeLists.txt","19c5e33cf8f3c4f3a01236d4fa1869d7f7497c84e07bb6b0ee98628692b550e7"),
)
SUFFIXES={".c",".h",".cc",".cpp",".hpp",".cxx",".hip",".py",".ps1",".rs"}
def require(ok,why):
    if not ok: raise RuntimeError(why)
def admit_provider_core(version,sha):
    require(version==CORE_VERSION and sha==CORE_WHEEL_SHA,"CocoIndex core exact concurrency profile differs")
def encoded(value):
    return (json.dumps(value,sort_keys=True,ensure_ascii=True,indent=2)+"\n").encode()
def save(path,value):
    with path.open("xb") as file: file.write(encoded(value))
def digest(data):
    return hashlib.sha256(data).hexdigest()
def read_json(path,limit=16*MIB):
    require(path.stat().st_size<=limit,"JSON receipt exceeds budget")
    return json.loads(path.read_bytes())
def source_selection(workspace,query_group,workflow_commit):
    require(query_group in QUERY_GROUPS,"unreviewed semantic query group")
    require(re.fullmatch(r"[0-9a-f]{40}",workflow_commit) is not None,"invalid workflow identity")
    workspace=workspace.resolve(strict=True)
    if query_group not in ("hipcomp","flitzzip-documentation"):
        return workspace,"strmt7/FlitzFS",workflow_commit
    reference=query_group=="flitzzip-documentation"
    candidate=workspace/(".ci-flitzzip-docs" if reference else ".ci-hipcomp")
    require(not candidate.is_symlink() and candidate.is_dir() and
        candidate.resolve(strict=True).is_relative_to(workspace),"candidate checkout boundary")
    return (candidate.resolve(strict=True),FLITZZIP_REPOSITORY,FLITZZIP_COMMIT) if reference else \
        (candidate.resolve(strict=True),HIPCOMP_REPOSITORY,HIPCOMP_COMMIT)
def verify_checkout(run,repo,commit):
    require(re.fullmatch(r"[0-9a-f]{40}",commit) is not None,"invalid source identity")
    actual=run(["git","-C",repo,"rev-parse","--show-toplevel"],30).decode().strip()
    require(Path(actual).resolve(strict=True)==repo.resolve(strict=True),"source Git root differs")
    require(run(["git","-C",repo,"rev-parse","HEAD"],30).decode().strip()==commit,
        "source commit differs from selected identity")
    run(["git","-C",repo,"diff","--exit-code","HEAD","--"],30)
def cgroup():
    require(sys.platform=="linux" and platform.machine().lower() in ("x86_64","amd64"),
        "this adapter requires Linux x86-64; use tools/dev/semantic_search.py on Windows")
    groups=Path("/proc/self/cgroup").read_text().splitlines()
    require(len(groups)==1 and groups[0].startswith("0::/"),"bounded cgroup-v2 execution required")
    group=Path("/sys/fs/cgroup")/groups[0].split("::",1)[1].lstrip("/")
    memory=(group/"memory.max").read_text().strip()
    tasks=(group/"pids.max").read_text().strip()
    quota,period=(group/"cpu.max").read_text().split()
    swap=(group/"memory.swap.max").read_text().strip()
    require(memory!="max" and 0<int(memory)<=3*GIB and tasks!="max" and 0<int(tasks)<=256 and
        quota!="max" and 0<int(quota)<=MAX_PROVIDER_CPUS*int(period) and swap=="0",
        "process-tree resource limits absent")
    return group,dict(memory_bytes=int(memory),tasks=int(tasks),cpu_quota=[int(quota),int(period)],swap_bytes=0)


def bound_provider_affinity(cpu_quota):
    quota,period=cpu_quota
    available=sorted(os.sched_getaffinity(0))
    limit=min(MAX_PROVIDER_CPUS,(quota+period-1)//period)
    selected=set(available[:limit])
    require(selected,"semantic CPU affinity is empty")
    os.sched_setaffinity(0,selected)
    require(os.sched_getaffinity(0)==selected,"semantic CPU affinity differs")
    return sorted(selected)


def cgroup_usage(group):
    usage={}
    for name in ("pids.peak","pids.events","memory.peak","memory.events"):
        try:
            usage[name]=(group/name).read_text(encoding="ascii").strip()
        except FileNotFoundError:
            continue
    return usage


def task_refusals(group):
    """Return this run's task-limit refusal count when the kernel reports it."""
    if group is None:
        return None
    try:
        counters=(group/"pids.events").read_text(encoding="ascii")
    except OSError:
        return None
    observed=re.search(r"^max[ \t]+([0-9]+)$",counters,re.MULTILINE)
    return int(observed.group(1)) if observed else None


class Provider:
    def __init__(self,root,repo,provider_cpus,repository="strmt7/FlitzFS",commit=None):
        self.repository=repository;self.commit=os.environ["GITHUB_SHA"] if commit is None else commit
        self.workflow_commit=os.environ["GITHUB_SHA"]
        require(re.fullmatch(r"[0-9a-f]{40}",self.workflow_commit) is not None,"invalid workflow identity")
        require(repository in ("strmt7/FlitzFS",HIPCOMP_REPOSITORY,FLITZZIP_REPOSITORY) and
            re.fullmatch(r"[0-9a-f]{40}",self.commit) is not None,"unreviewed semantic source identity")
        require(repository!=HIPCOMP_REPOSITORY or self.commit==HIPCOMP_COMMIT,
            "unreviewed candidate revision")
        require(repository!=FLITZZIP_REPOSITORY or self.commit==FLITZZIP_COMMIT,
            "unreviewed documentation reference revision")
        self.root=root;self.repo=repo;self.cpu_count=provider_cpus
        self.downloads=[];self.commands=[];self.package_bytes=0
        self.expanded_bytes=0;self.wheel_entries=0;self.log_number=0
        self.daemon_process=None;self.daemon_sequence=0;self.daemon_receipts=[]
        self.end=time.monotonic()+1150
        for leaf in ("home","temp","cache","packages","model","mirror","config","runtime"):
            (root/leaf).mkdir()
        self.env={key:os.environ[key] for key in ("PATH","LD_LIBRARY_PATH","HTTPS_PROXY","HTTP_PROXY","NO_PROXY")
                  if key in os.environ}
        threads=str(self.cpu_count)
        self.env.update(PROVIDER_THREAD_ENV)
        self.env.update(HOME=str(root/"home"),TMPDIR=str(root/"temp"),XDG_CACHE_HOME=str(root/"cache"),
            HF_HOME=str(root/"cache/huggingface"),COCOINDEX_CODE_DIR=str(root/"config"),
            COCOINDEX_CODE_RUNTIME_DIR=str(root/"runtime"),COCOINDEX_DISABLE_USAGE_TRACKING="1",
            COCOINDEX_CODE_DAEMON_SUPERVISED="1",
            HF_HUB_DISABLE_TELEMETRY="1",DO_NOT_TRACK="1",LITELLM_TELEMETRY="False",
            TOKENIZERS_PARALLELISM="false",
            CUDA_VISIBLE_DEVICES="",PYTHON_CPU_COUNT=threads,
            HIP_VISIBLE_DEVICES="",ROCR_VISIBLE_DEVICES="",PYTHONNOUSERSITE="1",
            PYTHONDONTWRITEBYTECODE="1",PIP_CONFIG_FILE="/dev/null",NO_COLOR="1",TERM="dumb")
        venv.EnvBuilder(with_pip=True).create(root/"venv")
        self.python=root/"venv/bin/python"
        self.ccc=root/"venv/bin/ccc"
    def run(self,args,seconds=180,cwd=None,json_output=False):
        require(time.monotonic()<self.end,"semantic overall deadline")
        require(shutil.disk_usage(self.root).free>=4*GIB,"semantic recovery disk reserve")
        self.log_number+=1
        path=self.root/("command-"+str(self.log_number)+".log")
        start=time.monotonic()
        error_path=self.root/("command-"+str(self.log_number)+".stderr.log")
        command=[str(arg) for arg in args]
        deadline=min(seconds,max(1,int(self.end-start)))
        timeout=None
        with path.open("xb") as output,error_path.open("xb") as errors:
            try:
                result=subprocess.run(command,cwd=cwd or self.root,env=self.env,
                    stdout=output,stderr=errors if json_output else subprocess.STDOUT,timeout=deadline)
                returncode=result.returncode
            except subprocess.TimeoutExpired as error:
                timeout=error
                returncode=None
        require(path.stat().st_size+error_path.stat().st_size<=16*MIB,"command output exceeds budget")
        data=path.read_bytes();stderr=error_path.read_bytes()
        self.commands.append(dict(argv=command,returncode=returncode,timed_out=timeout is not None,
            deadline_seconds=deadline,log=path.name,sha256=digest(data),stderr_log=error_path.name,
            stderr_sha256=digest(stderr),seconds=round(time.monotonic()-start,3)))
        save(self.root/"command-receipt-current.json" if self.log_number==1 else
            self.root/("command-receipt-"+str(self.log_number)+".json"),self.commands[-1])
        if timeout is not None or returncode:
            print((data+stderr)[-8192:].decode("utf-8","replace"),flush=True)
        if timeout is not None:
            raise timeout
        if returncode:
            raise SemanticCommandFailure("isolated command failed; native log retained: "+path.name)
        return data
    def pip(self,arguments,seconds=360):
        return self.run([self.python,"-m","pip","--isolated","--disable-pip-version-check","--no-cache-dir",*arguments],seconds)
    def download(self,url,target,limit,sha=None,size=None,git_blob=None):
        require(time.monotonic()<self.end,"download overall deadline")
        require(shutil.disk_usage(self.root).free>=4*GIB+min(limit,size if size is not None else limit),
            "download reserve unavailable")
        parsed=urllib.parse.urlsplit(url)
        require(parsed.scheme=="https" and parsed.hostname in
            ("github.com","files.pythonhosted.org","download.pytorch.org","download-r2.pytorch.org","huggingface.co","pypi.org"),
            "unreviewed download origin")
        request=urllib.request.Request(url,headers={"User-Agent":"FlitzFS-isolated-development"})
        count=0;hash256=hashlib.sha256()
        hash1=hashlib.sha1(("blob "+str(size)+"\0").encode()) if git_blob else None
        started=time.monotonic()
        try:
            with urllib.request.urlopen(request,timeout=30) as response,target.open("xb") as output:
                status=response.status
                require(urllib.parse.urlsplit(response.geturl()).scheme=="https","download redirected away from TLS")
                require(status==200,"native download HTTP failure")
                declared=response.headers.get("Content-Length")
                require(not declared or int(declared)<=limit,"declared download exceeds cap")
                while True:
                    require(time.monotonic()-started<240 and time.monotonic()<self.end,"native download deadline")
                    chunk=response.read(min(MIB,limit-count+1))
                    if not chunk: break
                    count+=len(chunk);require(count<=limit,"native download exceeds cap")
                    output.write(chunk);hash256.update(chunk)
                    if hash1:hash1.update(chunk)
            require(size is None or count==size,"native download size differs")
            require(sha is None or hash256.hexdigest()==sha,"native package digest differs")
            require(not git_blob or hash1.hexdigest()==git_blob,"native Git blob identity differs")
            row=dict(url=url,http_status=status,success=True,bytes=count,sha256=hash256.hexdigest(),
                file=str(target.relative_to(self.root)),captured_utc=datetime.datetime.now(datetime.timezone.utc).isoformat())
            self.downloads.append(row)
            save(self.root/("download-"+str(len(self.downloads))+".json"),row)
            return row
        except Exception as error:
            row=dict(url=url,success=False,error=str(error),received_bytes=count,
                retained_bytes=target.stat().st_size if target.exists() else 0,
                partial_sha256=hash256.hexdigest(),file=str(target.relative_to(self.root)))
            self.downloads.append(row)
            save(self.root/("download-"+str(len(self.downloads))+".json"),row)
            raise
    def native_json(self,url,name):
        path=self.root/name
        self.download(url,path,4*MIB)
        return read_json(path,4*MIB)
    def package_digest(self,name,version,info,index):
        archive=info.get("archive_info") or {}
        value=(archive.get("hashes") or {}).get("sha256")
        if not value:
            legacy=archive.get("hash","")
            if legacy.startswith("sha256="):value=legacy[7:]
        if value:
            require(re.fullmatch(r"[0-9a-f]{64}",value),"invalid resolver wheel digest")
            legacy=archive.get("hash")
            require(not legacy or legacy=="sha256="+value,"conflicting resolver wheel digests")
            return value
        # Dry-run metadata is not guaranteed to include a downloaded archive
        # hash. Obtain the expected identity from the ORIGINAL package authority,
        # never by treating the candidate's computed hash as its own validation.
        url=info["url"]
        if name=="torch":
            class Links(HTMLParser):
                def __init__(self):super().__init__();self.values=[]
                def handle_starttag(self,tag,attrs):
                    if tag=="a":
                        for key,value in attrs:
                            if key=="href" and value:
                                require(len(self.values)<40000,"CPU package-index link budget")
                                self.values.append(value)
            path=self.root/"torch-index.native.log"
            if not path.exists():
                self.download("https://download.pytorch.org/whl/cpu/torch/",path,8*MIB)
            parser=Links();parser.feed(path.read_text(encoding="utf-8"))
            expected=urllib.parse.urlsplit(url);matches=set()
            require(expected.scheme=="https" and expected.hostname in
                ("download.pytorch.org","download-r2.pytorch.org") and "/whl/cpu/" in expected.path,
                "CPU candidate has an unreviewed origin")
            for link in parser.values:
                item=urllib.parse.urlsplit(urllib.parse.urljoin("https://download.pytorch.org/whl/cpu/torch/",link))
                if item.scheme=="https" and item.hostname in ("download.pytorch.org","download-r2.pytorch.org") and \
                    urllib.parse.unquote(item.path)==urllib.parse.unquote(expected.path) and item.query==expected.query:
                    match=re.fullmatch(r"sha256=([0-9a-f]{64})",item.fragment)
                    if match:matches.add(match.group(1))
            require(len(matches)==1,"CPU wheel has no unique official package-index digest")
            return matches.pop()
        metadata=self.native_json("https://pypi.org/pypi/"+urllib.parse.quote(name,safe="")+"/"+
            urllib.parse.quote(version,safe="")+"/json","package-metadata-"+str(index)+".json")
        matches={row["digests"]["sha256"] for row in metadata["urls"]
                 if row["url"]==url and row.get("packagetype")=="bdist_wheel"}
        require(len(matches)==1,"wheel has no unique official PyPI digest: "+name+" "+version+" "+url)
        value=matches.pop()
        require(re.fullmatch(r"[0-9a-f]{64}",value),"invalid official package digest")
        return value
    def wheel_admit(self,path):
        require(path.suffix==".whl","only wheels are admitted")
        with zipfile.ZipFile(path) as archive:
            entries=archive.infolist();self.wheel_entries+=len(entries)
            require(len(entries)<=20000 and self.wheel_entries<=100000,"wheel entry budget")
            seen=set();expanded=0
            for entry in entries:
                # ZipInfo normalizes Windows separators and truncates NULs in
                # filename. Admit the original archive name, never that alias.
                name=entry.orig_filename;pure=PurePosixPath(name)
                require(name and name==entry.filename and not pure.is_absolute() and "\\" not in name and ":" not in name and
                    all(x not in ("",".","..") for x in pure.parts) and pure.as_posix()==name.rstrip("/") and name not in seen,
                    "unsafe or duplicate wheel path")
                seen.add(name)
                kind=stat.S_IFMT(entry.external_attr>>16)
                require(kind in (0,stat.S_IFREG,stat.S_IFDIR),"wheel link/special entry rejected")
                require(0<=entry.file_size<=GIB,"wheel member budget")
                expanded+=entry.file_size
            require(expanded<=2*GIB and self.expanded_bytes+expanded<=4*GIB,"wheel expanded budget")
            self.expanded_bytes+=expanded
    def provision(self):
        coco=self.root/"packages"/f"cocoindex_code-{VERSION}-py3-none-any.whl"
        self.download(WHEEL_URL,coco,MIB,WHEEL_SHA,WHEEL_BYTES)
        cpu_report=self.root/"cpu-resolver.json"
        self.pip(["install","--dry-run","--no-deps","--only-binary=:all:","--report",cpu_report,
            "--index-url","https://download.pytorch.org/whl/cpu","torch"])
        items=read_json(cpu_report)["install"]
        cpu=next(x for x in items if x["metadata"]["name"].lower()=="torch")
        torch=cpu["metadata"]["version"]
        require(re.fullmatch(r"[A-Za-z0-9.+!-]+",torch) and "+cpu" in torch,"CPU-only Torch wheel unavailable for this interpreter")
        cpu_info=cpu["download_info"]
        cpu_url=urllib.parse.urldefrag(cpu_info["url"]).url
        parsed=urllib.parse.urlsplit(cpu_url)
        require(parsed.scheme=="https" and parsed.hostname in ("download.pytorch.org","download-r2.pytorch.org")
            and "/whl/cpu/" in parsed.path,"CPU candidate origin differs")
        cpu_sha=self.package_digest("torch",torch,cpu_info,-1)
        cpu_requirement="torch @ "+cpu_url+"#sha256="+cpu_sha
        constraints=self.root/"cpu-constraints.txt"
        with constraints.open("x",encoding="utf-8") as file:file.write("torch=="+torch+"\n")
        report=self.root/"provider-resolver.json"
        self.pip(["install","--dry-run","--ignore-installed","--only-binary=:all:","--report",report,
            "--index-url","https://pypi.org/simple",
            "-c",constraints,"cocoindex-code[full] @ "+coco.as_uri(),cpu_requirement,"pip"],480)
        packages=read_json(report)["install"]
        require(0<len(packages)<=220,"provider package-count budget")
        lines=[];identities=[];core_seen=False
        for package_index,package in enumerate(packages):
            metadata=package["metadata"];name=metadata["name"].lower().replace("_","-")
            require(re.fullmatch(r"[a-z0-9][a-z0-9.-]*",name) and
                not any(word in name for word in ("nvidia","cuda","triton","rocm")),"GPU runtime package rejected")
            info=package["download_info"];url=info["url"]
            if name=="cocoindex-code":
                sha=WHEEL_SHA
                require(metadata["version"]==VERSION and url==coco.as_uri() and
                    digest(coco.read_bytes())==WHEEL_SHA,"CocoIndex pin differs")
                path=coco
            else:
                sha=self.package_digest(name,metadata["version"],info,package_index)
                if name=="cocoindex":
                    require(not core_seen,"duplicate CocoIndex core resolver identity")
                    admit_provider_core(metadata["version"],sha)
                    core_seen=True
                if name=="torch":
                    require(metadata["version"]==torch and "/whl/cpu/" in url,"Torch is not CPU-only")
                leaf=urllib.parse.unquote(urllib.parse.urlsplit(url).path).rsplit("/",1)[-1]
                require(leaf and leaf.endswith(".whl") and "/" not in leaf and "\\" not in leaf and ":" not in leaf,
                    "unsafe wheel name")
                path=self.root/"packages"/leaf
                receipt=self.download(url,path,GIB,sha)
                self.package_bytes+=receipt["bytes"]
                require(self.package_bytes<=2*GIB,"aggregate wheel download budget")
            self.wheel_admit(path)
            lines.append(name+" @ "+path.as_uri()+" --hash=sha256:"+sha)
            identities.append(dict(name=name,version=metadata["version"],sha256=sha,native_url=url))
        require(core_seen,"CocoIndex core resolver identity absent")
        lock=self.root/"provider.lock"
        with lock.open("x",encoding="utf-8") as file:file.write("\n".join(lines)+"\n")
        self.pip(["install","--no-index","--no-deps","--require-hashes","-r",lock],480)
        self.pip(["check"],60)
        data=self.run([self.python,"-c",
            "import importlib.metadata as m,json,os,torch; "
            "assert torch.version.cuda is None and torch.version.hip is None; "
            f"assert m.version('cocoindex') == {CORE_VERSION!r}; "
            f"assert os.process_cpu_count() == len(os.sched_getaffinity(0)) == {self.cpu_count}; "
            "print(json.dumps({'torch':m.version('torch'),'cocoindex-code':m.version('cocoindex-code'),"
            "'cocoindex':m.version('cocoindex'),'pip':m.version('pip'),'cpu_only':True,"
            "'python_cpus':os.process_cpu_count()}))"],60)
        print(data.decode().strip(),flush=True)
        require(self.run([self.ccc,"version"],30).decode().strip()==VERSION,"CocoIndex executable version differs")
        save(self.root/"packages.json",identities)
    def model(self):
        info=self.native_json("https://huggingface.co/api/models/"+MODEL,"model-current.json")
        revision=info["sha"];require(re.fullmatch(r"[0-9a-f]{40}",revision),"model commit unavailable")
        info=self.native_json("https://huggingface.co/api/models/"+MODEL+"/revision/"+revision+"?blobs=true","model-pinned.json")
        require(info["sha"]==revision,"model revision changed")
        rows=[];total=0
        for sibling in info["siblings"]:
            name=sibling["rfilename"];pure=PurePosixPath(name)
            if pure.suffix not in (".json",".txt",".safetensors"):continue
            if pure.parts[0] in ("onnx","openvino"):continue
            require(not pure.is_absolute() and "\\" not in name and ":" not in name and
                all(x not in ("",".","..") for x in pure.parts),"unsafe model path")
            require(len(rows)<24,"model file-count budget")
            size=sibling["size"];require(type(size) is int and 0<size<=160*MIB,"model member budget")
            total+=size;require(total<=256*MIB,"model aggregate budget")
            path=self.root/"model"/pure
            path.parent.mkdir(parents=True,exist_ok=True)
            lfs=sibling.get("lfs")
            sha=lfs["sha256"] if lfs else None
            blob=None if lfs else sibling["blobId"]
            require(re.fullmatch(r"[0-9a-f]{64}",sha) if lfs else
                re.fullmatch(r"[0-9a-f]{40}",blob),"model file identity unavailable")
            rows.append(self.download("https://huggingface.co/"+MODEL+"/resolve/"+revision+"/"+
                urllib.parse.quote(name,safe="/"),path,160*MIB,sha,size,blob))
        names={PurePosixPath(r["file"]).name for r in rows}
        require({"config.json","modules.json","model.safetensors"}<=names and
            ("tokenizer.json" in names or "vocab.txt" in names),"model snapshot incomplete")
        modules=read_json(self.root/"model/modules.json",MIB)
        allowed={"sentence_transformers.models.Transformer","sentence_transformers.models.Pooling",
                 "sentence_transformers.models.Normalize"}
        require(isinstance(modules,list) and modules and all(x["type"] in allowed for x in modules),
            "unreviewed model module")
        save(self.root/"model-receipt.json",dict(repository=MODEL,revision=revision,files=rows,bytes=total))
        return revision
    def candidate_notices(self):
        if self.repository!=HIPCOMP_REPOSITORY:return
        notices=[]
        for name,output,expected in HIPCOMP_NOTICES:
            source=self.repo/name
            require(not source.is_symlink() and source.is_file() and
                source.resolve().is_relative_to(self.repo) and source.stat().st_size<=MIB,
                "candidate notice boundary")
            data=source.read_bytes()
            require(digest(data)==expected,"candidate notice digest differs")
            with (self.root/output).open("xb") as file:file.write(data)
            notices.append(dict(path=name,file=output,bytes=len(data),sha256=expected))
        save(self.root/"source-notices.json",dict(repository=self.repository,commit=self.commit,notices=notices))
    def inventory(self, paths=None):
        raw=self.run(["git","-C",self.repo,"ls-files","-z"],30)
        entries=[]
        for raw_name in raw.split(b"\0"):
            if not raw_name:continue
            name=raw_name.decode("utf-8");pure=PurePosixPath(name)
            if paths is not None and name not in paths:continue
            if pure.parts[0] in ("tests","third_party",".github"):continue
            candidate=self.repository==HIPCOMP_REPOSITORY
            if candidate and any(part in ("test","tests") for part in pure.parts):continue
            suffixes=SUFFIXES|{".cu",".cuh"} if candidate else SUFFIXES
            if getattr(self,"documentation",False):
                if pure.suffix!=".md":continue
            elif pure.suffix not in suffixes and pure.name!="CMakeLists.txt":continue
            require(not pure.is_absolute() and "\\" not in name and
                all(x not in ("",".","..") for x in pure.parts),"unsafe source path")
            source=self.repo/pure
            require(not source.is_symlink() and source.is_file() and source.resolve().is_relative_to(self.repo),
                "source path escaped repository")
            data=source.read_bytes()
            require(len(data)<=MIB and b"\0" not in data,"source file outside text/size bound")
            entries.append(dict(path=name,bytes=len(data),sha256=digest(data)))
        entries.sort(key=lambda x:x["path"])
        if paths is not None:
            require({item["path"] for item in entries}==paths,"curated semantic inventory is incomplete")
        require(0<len(entries)<=512 and sum(x["bytes"] for x in entries)<=16*MIB,"source inventory budget")
        return entries
    def retain_daemon_tail(self,name):
        """Preserve the latest 64 KiB of the private daemon log."""
        try:
            with (self.root/"runtime/daemon.log").open("rb") as diagnostic:
                limit=64*1024
                end=diagnostic.seek(0,os.SEEK_END)
                diagnostic.seek(max(0,end-limit))
                with (self.root/name).open("xb") as retained:
                    retained.write(diagnostic.read(limit))
        except FileNotFoundError:
            pass
        except OSError as error:
            print(f"semantic daemon diagnostic unavailable: {error}",file=sys.stderr,flush=True)

    def start_daemon(self):
        """Start one owned CPU provider and require its exact thread/PID receipt."""
        require(self.daemon_process is None and time.monotonic()<self.end,"semantic daemon already active or deadline")
        require(self.env.get("COCOINDEX_CODE_DAEMON_SUPERVISED")=="1","semantic daemon supervision not admitted")
        pid_path=self.root/"runtime/daemon.pid"
        require(not pid_path.exists(),"stale semantic daemon PID file")
        self.daemon_sequence+=1
        startup=self.root/("daemon-startup-"+str(self.daemon_sequence)+".json")
        require(not startup.exists(),"semantic daemon startup receipt already exists")
        with (self.root/"runtime/daemon.log").open("ab") as diagnostic:
            self.daemon_process=subprocess.Popen([str(self.python),"-c",DAEMON_BOOTSTRAP,str(startup)],
                cwd=self.root/"mirror",env=self.env,stdin=subprocess.DEVNULL,
                stdout=diagnostic,stderr=subprocess.STDOUT)
        deadline=min(self.end,time.monotonic()+45)
        while True:
            require(self.daemon_process.poll() is None,"semantic daemon exited before CPU admission")
            try:observed_pid=pid_path.read_text(encoding="ascii").strip()
            except FileNotFoundError:observed_pid=""
            if observed_pid:
                require(observed_pid==str(self.daemon_process.pid),"owned semantic daemon startup PID differs")
                if startup.exists():break
            require(time.monotonic()<deadline,"semantic daemon startup deadline")
            time.sleep(0.05)
        receipt=read_json(startup)
        require(receipt["pid"]==self.daemon_process.pid and receipt["threads"]==receipt["interop_threads"]==1 and
            receipt["cpu_only"] is True and receipt["affinity"]==sorted(os.sched_getaffinity(0)) and
            receipt["requested_limits"]==PROVIDER_THREAD_ENV,
            "semantic daemon CPU startup receipt differs")
        self.daemon_receipts.append(dict(startup=startup.name,sha256=digest(startup.read_bytes()),pid=receipt["pid"]))

    def request_daemon_stop(self):
        """Confirm retirement through the official private daemon CLI."""
        stopped=self.run([self.ccc,"daemon","stop"],30,self.root/"mirror").strip()
        require(stopped in (b"Daemon stopped.",b"Daemon is not running."),"semantic daemon retirement unconfirmed")

    def stop_daemon(self):
        """Retire/reap only the owned child; no new daemon until it exits."""
        process=self.daemon_process
        if process is None:return
        receipt=dict(pid=process.pid,cli_confirmed=False,forced=False)
        try:
            if process.poll() is None:
                pid_path=self.root/"runtime/daemon.pid"
                try:observed_pid=pid_path.read_text(encoding="ascii").strip()
                except FileNotFoundError:observed_pid=""
                if observed_pid==str(process.pid):
                    self.request_daemon_stop()
                    receipt["cli_confirmed"]=True
                else:require(process.poll() is not None,"owned semantic daemon PID differs")
            require(process.wait(timeout=10)==0,"semantic daemon did not exit cleanly")
        finally:
            if process.poll() is None:
                receipt["forced"]=True
                process.terminate()
                try:process.wait(timeout=5)
                except subprocess.TimeoutExpired:
                    process.kill();process.wait(timeout=5)
            receipt["returncode"]=process.poll()
            self.daemon_process=None
            retirement=self.root/("daemon-retirement-"+str(self.daemon_sequence)+".json")
            save(retirement,receipt)
            self.daemon_receipts.append(dict(retirement=retirement.name,sha256=digest(retirement.read_bytes()),**receipt))

    def index_sources(self,group):
        """Build a complete private index with one owned retry on confirmed task pressure."""
        def attempt():
            indexed=self.run([self.ccc,"index"],360,self.root/"mirror").decode("utf-8","replace")
            print(indexed[-2200:],flush=True)
            errors=re.search(r"error:\s*([0-9]+)(?:\D|$)",indexed)
            chunks=re.search(r"Chunks:\s*([0-9]+)",indexed)
            return (int(errors.group(1)) if errors else None,int(chunks.group(1)) if chunks else 0)

        before=task_refusals(group)
        initial_failure=None
        try:errors,chunks=attempt()
        except SemanticCommandFailure as error:
            initial_failure=error;errors=None;chunks=0
        if initial_failure is not None or errors:
            after=task_refusals(group)
            if before is not None and after is not None and after>before:
                self.retain_daemon_tail("daemon-index-retry-tail.log")
                save(self.root/"index-retry-trigger.json",dict(task_refusals_before=before,task_refusals_after=after,
                    partial_errors=errors,partial_chunks=chunks,command_failed=initial_failure is not None))
                self.stop_daemon()
                self.start_daemon()
                errors,chunks=attempt()
            elif initial_failure is not None:raise initial_failure
        require(errors==0 and chunks>0,"index did not report successful chunks")

    def route(self,revision,query_group="filesystem",*,group=None):
        require(query_group in QUERY_GROUPS,"unreviewed semantic query group")
        expected=HIPCOMP_REPOSITORY if query_group=="hipcomp" else \
            FLITZZIP_REPOSITORY if query_group=="flitzzip-documentation" else "strmt7/FlitzFS"
        require(self.repository==expected,"semantic source/query binding differs")
        self.documentation=query_group in ("documentation","flitzzip-documentation")
        queries=QUERY_GROUPS[query_group]
        paths=FILESYSTEM_SMOKE_PATHS if query_group=="filesystem-smoke" else None
        entries=self.inventory(paths);binding=digest(encoded(entries))
        save(self.root/"source-inventory.json",entries)
        for entry in entries:
            target=self.root/"mirror"/entry["path"];target.parent.mkdir(parents=True,exist_ok=True)
            data=(self.repo/entry["path"]).read_bytes();require(digest(data)==entry["sha256"],"source changed before copy")
            with target.open("xb") as file:file.write(data)
        global_settings=dict(embedding=dict(provider="sentence-transformers",model=str(self.root/"model"),device="cpu"),
            daemon=dict(idle_timeout_minutes=1,keep_alive_with_mcp=False))
        overrides=[dict(ext="hip",lang="cpp")]
        if self.repository==HIPCOMP_REPOSITORY:
            overrides.extend(dict(ext=ext,lang="cpp") for ext in ("cu","cuh"))
        project=dict(include_patterns=["**/*"],exclude_patterns=[".cocoindex_code/**"],
            language_overrides=overrides,max_file_size=MIB)
        save(self.root/"config/global_settings.yml",global_settings)
        (self.root/"mirror/.cocoindex_code").mkdir()
        save(self.root/"mirror/.cocoindex_code/settings.yml",project)
        config_digest=digest(encoded([global_settings,project]))
        by_path={entry["path"]:entry for entry in entries};receipts=[]
        completed=False
        try:
            self.start_daemon()
            self.index_sources(group)
            for index,query in enumerate(queries):
                raw=self.run([self.ccc,"search","--limit","5","--json",query],120,self.root/"mirror",json_output=True)
                require(len(raw)<=2*MIB,"semantic response budget")
                response=json.loads(raw)
                require(response.get("success") is True and isinstance(response.get("results"),list) and
                    0<len(response["results"])<=5,"semantic query failed or returned no results")
                hits=[]
                for hit in response["results"]:
                    name=hit["file_path"];start=hit["start_line"];end=hit["end_line"]
                    require(name in by_path and type(start) is int and type(end) is int and 1<=start<=end and
                        isinstance(hit["score"],(int,float)) and math.isfinite(hit["score"]) and
                        isinstance(hit["content"],str) and len(hit["content"].encode())<=128*1024,
                        "invalid semantic candidate")
                    lines=(self.repo/name).read_text(encoding="utf-8").splitlines(keepends=True)
                    content=hit["content"].strip()
                    require(end<=len(lines)+1 and content and content in "".join(lines[start-1:end]),
                        "semantic candidate does not match its reported source lines")
                    hits.append(dict(path=name,start_line=start,end_line=end,score=hit["score"],
                        file_sha256=by_path[name]["sha256"],excerpt=" ".join(hit["content"].split())[:240]))
                require(digest(encoded(self.inventory(paths)))==binding,"live source changed during semantic search")
                row=dict(commit=self.commit,repository=self.repository,workflow_commit=self.workflow_commit,source_sha256=binding,
                    config_sha256=config_digest,provider=VERSION,provider_wheel_sha256=WHEEL_SHA,
                    model=MODEL,model_revision=revision,query=query,query_sha256=digest(query.encode()),
                    native_response_sha256=digest(raw),hits=hits,
                    completed_utc=datetime.datetime.now(datetime.timezone.utc).isoformat())
                save(self.root/("search-"+str(index)+".json"),row);receipts.append(row)
                distinct=[]
                for hit in hits:
                    if hit["path"] not in {x["path"] for x in distinct}:distinct.append(hit)
                    if len(distinct)==5:break
                if paths is not None:
                    distinct=[{key:hit[key] for key in ("path","start_line","end_line","score")} for hit in distinct]
                print(json.dumps(dict(semantic_query=query,source_sha256=binding,hits=distinct)),flush=True)
            completed=True
        finally:
            try:
                self.stop_daemon()
            except Exception as error:
                if completed:raise
                print(f"semantic daemon cleanup failed: {error}",file=sys.stderr,flush=True)
            if not completed:
                self.retain_daemon_tail("daemon-failure-tail.log")
        save(self.root/"routing-receipt.json",dict(experimental=True,commit=self.commit,
            repository=self.repository,workflow_commit=self.workflow_commit,source_sha256=binding,source_files=len(entries),config_sha256=config_digest,
            provider_version=VERSION,model_revision=revision,query_group=query_group,actual_searches=len(receipts),cpu_only=True,
            shared_mcp_modified=False,commands=self.commands,daemon_supervision=self.daemon_receipts))
def main():
    group,limits=cgroup()
    parser=argparse.ArgumentParser();parser.add_argument("--output",required=True,type=Path)
    parser.add_argument("--query-group",choices=tuple(QUERY_GROUPS),default="filesystem")
    args=parser.parse_args()
    workspace=Path(__file__).resolve().parents[2]
    repo,repository,commit=source_selection(workspace,args.query_group,os.environ["GITHUB_SHA"])
    temporary=Path(os.environ["RUNNER_TEMP"]).resolve(strict=True)
    root=args.output.resolve()
    require(root!=temporary and root.is_relative_to(temporary) and
        shutil.disk_usage(temporary).free>=12*GIB,"fresh hosted output and 12 GiB free headroom required")
    cpus=bound_provider_affinity(limits["cpu_quota"])
    root.mkdir(exist_ok=False)
    save(root/"resource-limits.json",dict(limits=limits,python=sys.version,
        python_cpus=len(cpus),cpu_affinity=cpus,commit=os.environ["GITHUB_SHA"]))
    try:
        provider=Provider(root,repo,len(cpus),repository,commit)
        verify_checkout(provider.run,workspace,os.environ["GITHUB_SHA"])
        if repo!=workspace:verify_checkout(provider.run,repo,commit)
        provider.candidate_notices()
        provider.provision()
        revision=provider.model()
        provider.route(revision,args.query_group,group=group)
    finally:
        try:
            save(root/"resource-use.json",cgroup_usage(group))
        except OSError as error:
            print(f"semantic cgroup counters unavailable: {error}",file=sys.stderr,flush=True)
if __name__=="__main__":
    main()
