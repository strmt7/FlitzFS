#!/usr/bin/env python3
"""Official checksum-pinned CMake/LLVM in fresh private directories."""
import argparse
from contextlib import contextmanager
import hashlib
import http.client
import json
import os
import platform
import re
from pathlib import Path, PurePosixPath
import shutil
import stat
import subprocess
import sys
import tarfile
import tempfile
import time
import urllib.error
import urllib.request
import zipfile

MIB=1024**2
GIB=1024**3
ARTIFACTS={
    ("cmake","linux"):("4.5.2","https://github.com/Kitware/CMake/releases/download/v4.5.2/cmake-4.5.2-linux-x86_64.tar.gz",
        66999551,"0a00a79ae6bf9f829d9b88a9b1a770db7a5d6fc188cc18cdec698916ec9c257a"),
    ("cmake","win32"):("4.5.2","https://github.com/Kitware/CMake/releases/download/v4.5.2/cmake-4.5.2-windows-x86_64.zip",
        56586402,"146cb18047db605762c0ac1297fc52236d6d03ac0b866a40bbd680534d96d01d"),
    ("llvm","linux"):("23.1.8","https://github.com/llvm/llvm-project/releases/download/llvmorg-23.1.8/LLVM-23.1.8-Linux-X64.tar.zst",
        1196156092,"d14d3b1a4aa77813d489e79ea27c9dd8f9d560f6be416ece307dffaf8e3a4c0b"),
}
MAX_ENTRIES=100000
MAX_EXPANDED=50*GIB
MAX_SELECTED=2*GIB
MAX_MEMBER=768*MIB
DOWNLOAD_SECONDS=300
DOWNLOAD_ATTEMPTS=3
TRANSIENT_TRANSPORT_ERRORS=(ConnectionError,TimeoutError,http.client.IncompleteRead)

def hosted():
    if sys.version_info<(3,14):
        raise RuntimeError("Python 3.14+ required for bounded native Zstandard tar streams")
    if sys.platform not in ("linux","win32") or platform.machine().lower() not in ("x86_64","amd64"):
        raise RuntimeError("unqualified OS/architecture")
    if sys.platform=="linux":
        import resource
        resource.setrlimit(resource.RLIMIT_AS,(4*GIB,4*GIB))
        resource.setrlimit(resource.RLIMIT_CPU,(720,720))
        resource.setrlimit(resource.RLIMIT_CORE,(0,0))

def archive_name(name):
    if not name or any(c in name for c in ("\\",":","\x00","\n","\r")):
        raise RuntimeError("unsafe archive name")
    path=PurePosixPath(name)
    if path.is_absolute() or ".." in path.parts:
        raise RuntimeError("archive traversal")
    return "/".join(path.parts)

def link_target(name,target,hard=False):
    if not target or PurePosixPath(target).is_absolute() or any(c in target for c in ("\\",":","\x00","\n","\r")):
        raise RuntimeError("unsafe tool link")
    parts=[] if hard else list(PurePosixPath(name).parent.parts)
    for item in PurePosixPath(target).parts:
        if item=="..":
            if not parts:
                raise RuntimeError("tool link escapes output")
            parts.pop()
        elif item!=".":
            parts.append(item)
    if not parts:
        raise RuntimeError("empty tool link target")
    return "/".join(parts)

class TransferInterrupted(RuntimeError):
    """A publisher transfer failed before the complete artifact arrived."""

def transport(operation,*args,**kwargs):
    try:
        return operation(*args,**kwargs)
    except (*TRANSIENT_TRANSPORT_ERRORS,urllib.error.URLError) as error:
        reason=error.reason if isinstance(error,urllib.error.URLError) else error
        if not isinstance(reason,TRANSIENT_TRANSPORT_ERRORS):
            raise
        raise TransferInterrupted(type(reason).__name__) from error

def download(url,path,expected_bytes,expected_sha,*,deadline=None):
    if deadline is None:
        deadline=time.monotonic()+DOWNLOAD_SECONDS
    available=deadline-time.monotonic()
    if available<=0:
        raise TimeoutError("tool download deadline")
    digest=hashlib.sha256()
    total=0
    request=urllib.request.Request(url,headers={"User-Agent":"FlitzFS-hosted-build-tools"})
    with path.open("xb") as output,transport(urllib.request.urlopen,request,timeout=min(30,available)) as response:
        declared=response.headers.get("Content-Length")
        if declared is not None and int(declared)!=expected_bytes:
            raise RuntimeError("unexpected official artifact length")
        while True:
            if time.monotonic()>=deadline:
                raise TimeoutError("tool download deadline")
            block=transport(response.read,MIB)
            if not block:
                break
            total+=len(block)
            if total>expected_bytes:
                raise RuntimeError("tool download budget")
            digest.update(block);output.write(block)
    if time.monotonic()>=deadline:
        raise TimeoutError("tool download deadline")
    if total!=expected_bytes or digest.hexdigest()!=expected_sha:
        raise RuntimeError("official tool artifact digest/length mismatch")
    return dict(url=url,bytes=total,sha256=digest.hexdigest())

def download_with_retry(url,path,expected_bytes,expected_sha):
    deadline=time.monotonic()+DOWNLOAD_SECONDS
    for attempt in range(1,DOWNLOAD_ATTEMPTS+1):
        candidate=path if attempt==1 else path.with_stem(f"{path.stem}.attempt-{attempt}")
        try:
            receipt=download(url,candidate,expected_bytes,expected_sha,deadline=deadline)
            return candidate,dict(receipt,download_attempts=attempt)
        except TransferInterrupted as error:
            if attempt==DOWNLOAD_ATTEMPTS or time.monotonic()+attempt>=deadline:
                raise
            print(f"Official artifact transfer interrupted on attempt {attempt} ({error}). Retrying.",
                file=sys.stderr)
            time.sleep(attempt)

def prefix_of(entries):
    names=[PurePosixPath(n).parts for n in entries]
    tops={parts[0] for parts in names if parts}
    if len(tops)==1:
        top=next(iter(tops))
        if top not in ("bin","lib","include","share"):
            return top
    return ""

def choose(entries,prefix,kind):
    selected=set()
    for name,item in entries.items():
        parts=PurePosixPath(name).parts
        rel=parts[1:] if prefix else parts
        if not rel or item["kind"]=="dir":
            continue
        wanted=kind=="cmake"
        if kind=="llvm":
            wanted=(rel[0]=="bin" and rel[-1] in ("clang","clang++","clang-23","lld","ld.lld"))
            wanted=wanted or (rel[0] in ("lib","lib64") and (".so" in rel[-1] or (len(rel)>1 and rel[1]=="clang")))
            wanted=wanted or (len(rel)>1 and rel[:2]==("include","c++"))
        if wanted:
            selected.add(name)
    pending=list(selected)
    while pending:
        name=pending.pop();item=entries[name]
        if item["kind"] in ("symlink","hardlink"):
            target=link_target(name,item["target"],item["kind"]=="hardlink")
            if target not in entries or (prefix and not target.startswith(prefix+"/")):
                raise RuntimeError("selected tool link target missing/outside package")
            if target not in selected:
                selected.add(target);pending.append(target)
    total=0
    for name in selected:
        item=entries[name]
        if item["kind"] not in ("file","symlink","hardlink"):
            raise RuntimeError("selected tool is not an ordinary file/link")
        if item["size"]<0 or item["size"]>MAX_MEMBER:
            raise RuntimeError("tool member size budget")
        if item["kind"]=="file":
            total+=item["size"]
    limit=512*MIB if kind=="cmake" else MAX_SELECTED
    if total>limit:
        raise RuntimeError("tool extraction budget")
    return selected,total

def copy_exact(source,target,size,mode,*,digest=None):
    target.parent.mkdir(parents=True,exist_ok=True)
    remaining=size
    with target.open("xb") as output:
        while remaining:
            block=source.read(min(MIB,remaining))
            if not block:
                raise RuntimeError("truncated tool member")
            if digest is not None:
                digest.update(block)
            output.write(block);remaining-=len(block)
        if source.read(1):
            raise RuntimeError("tool member exceeded declared length")
    if os.name=="posix":
        target.chmod(0o755 if mode&0o111 else 0o644)

MAX_TOOL_WINDOW=2*GIB

def zstd_window(header):
    if len(header)<6 or header[:4]!=b"\x28\xb5\x2f\xfd" or header[4]&8:
        raise RuntimeError("unsupported/truncated tool Zstandard header")
    descriptor=header[4];single=bool(descriptor&32);position=5
    if single:
        size=(1,2,4,8)[descriptor>>6]
        position+=(0,1,2,4)[descriptor&3]
        if position+size>len(header):
            raise RuntimeError("truncated single-segment tool header")
        window=int.from_bytes(header[position:position+size],"little")
        if size==2:
            window+=256
    else:
        field=header[position];base=1<<(10+(field>>3))
        window=base+(base//8)*(field&7)
    if window>MAX_TOOL_WINDOW:
        raise RuntimeError("tool decoder window exceeds explicit 2 GiB cap")
    return window

@contextmanager
def tar_stream(archive,kind):
    if kind=="llvm":
        from compression.zstd import ZstdFile,DecompressionParameter
        with archive.open("rb") as source:
            window=zstd_window(source.read(18))
        available=None
        with Path("/proc/meminfo").open(encoding="ascii") as memory:
            for line in memory:
                fields=line.split()
                if len(fields)==3 and fields[0]=="MemAvailable:" and fields[2]=="kB":
                    available=int(fields[1])*1024
                    break
        if available is None or available<window+2*GIB:
            raise RuntimeError("insufficient verified tool decoder memory headroom")
        # Explicit admitted window, not the smaller stdlib tar-stream default.
        # ZstdFile.close releases its buffered decoder before the next pass.
        with ZstdFile(archive,"rb",options={DecompressionParameter.window_log_max:31}) as decoded:
            with tarfile.open(fileobj=decoded,mode="r|",stream=True) as package:
                yield package
    else:
        with tarfile.open(archive,mode="r|gz",stream=True) as package:
            yield package

def extract_tar(archive,destination,kind):
    entries={};expanded=0;deadline=time.monotonic()+480
    # Metadata/selection pass: no extraction or links yet.
    with tar_stream(archive,kind) as package:
        for member in package:
            if time.monotonic()>deadline:
                raise TimeoutError("tool archive scan deadline")
            name=archive_name(member.name)
            if not name:
                continue
            if name in entries or len(entries)>=MAX_ENTRIES:
                raise RuntimeError("duplicate/member-count tool archive budget")
            typ="file" if member.isfile() else ("dir" if member.isdir() else
                ("symlink" if member.issym() else ("hardlink" if member.islnk() else "special")))
            if member.size<0:
                raise RuntimeError("negative archive member size")
            expanded+=member.size
            if expanded>MAX_EXPANDED:
                raise RuntimeError("expanded archive scan budget")
            entries[name]=dict(kind=typ,size=member.size,mode=member.mode,target=member.linkname)
    prefix=prefix_of(entries);selected,total=choose(entries,prefix,kind)
    if shutil.disk_usage(destination.parent).free<total+4*GIB:
        raise RuntimeError("insufficient admitted extraction reserve")
    destination.mkdir()
    with tar_stream(archive,kind) as package:
        for member in package:
            if time.monotonic()>deadline:
                raise TimeoutError("tool extraction deadline")
            name=archive_name(member.name)
            if name in selected and entries[name]["kind"]=="file":
                source=package.extractfile(member)
                if source is None:
                    raise RuntimeError("missing selected tool stream")
                with source:
                    copy_exact(source,destination/name,member.size,member.mode)
    pending={n for n in selected if entries[n]["kind"] in ("symlink","hardlink")}
    for _ in range(len(pending)+1):
        progressed=False
        for name in list(pending):
            item=entries[name];resolved=link_target(name,item["target"],item["kind"]=="hardlink")
            target=destination/resolved;path=destination/name
            if target.exists():
                if not target.resolve().is_relative_to(destination.resolve()):
                    raise RuntimeError("tool link escaped fresh fixture")
                path.parent.mkdir(parents=True,exist_ok=True)
                if item["kind"]=="hardlink":
                    os.link(target,path)
                else:
                    os.symlink(os.path.relpath(target,path.parent),path)
                pending.remove(name);progressed=True
        if not pending:
            break
        if not progressed:
            raise RuntimeError("cyclic or missing tool link target")
    details=dict(archive_entries=len(entries),archive_expanded_bytes=expanded,
        extracted_files=len(selected),extracted_bytes=total,package_prefix=prefix)
    if kind=="llvm":
        with archive.open("rb") as source:
            details["decoder_window_bytes"]=zstd_window(source.read(18))
        details["decoder_window_cap_bytes"]=MAX_TOOL_WINDOW
    return destination/prefix,details

def zip_digest(stream,size):
    if not 0<=size<=MAX_MEMBER:
        raise RuntimeError("ZIP identity read budget")
    digest=hashlib.sha256()
    while size:
        block=stream.read(min(MIB,size))
        if not block:
            raise RuntimeError("truncated ZIP input")
        digest.update(block);size-=len(block)
    if stream.read(1):
        raise RuntimeError("oversize ZIP input")
    return digest.hexdigest()

def extract_pinned_zip(archive,destination,size,digest):
    # Recheck the downloaded ZIP on the very handle passed to ZipFile.
    with archive.open("rb") as source:
        if zip_digest(source,size)!=digest:
            raise RuntimeError("staged ZIP digest mismatch")
        source.seek(0)
        return extract_zip(source,destination)

def zip_inventory(destination,prefix,files):
    # Private staging snapshot. Never descend into names absent from the ZIP.
    directories={p.as_posix() for name in files for p in PurePosixPath(name).parents}
    pending=set(files)
    stack=[(destination,".")]
    while stack:
        path,name=stack.pop()
        info=path.lstat()
        if os.name=="nt" and info.st_file_attributes&stat.FILE_ATTRIBUTE_REPARSE_POINT:
            raise RuntimeError("ZIP output reparse point")
        if name in directories:
            directories.remove(name)
            if not stat.S_ISDIR(info.st_mode):
                raise RuntimeError("ZIP output directory mismatch")
            with os.scandir(path) as entries:
                for entry in entries:
                    child=entry.name if name=="." else name+"/"+entry.name
                    if child not in pending and child not in directories:
                        raise RuntimeError("unexpected ZIP output")
                    stack.append((path/entry.name,child))
            continue
        pending.remove(name)
        size,expected=files[name]
        if not stat.S_ISREG(info.st_mode) or info.st_nlink!=1 or info.st_size!=size:
            raise RuntimeError("ZIP output file mismatch")
        with path.open("rb") as source:
            if zip_digest(source,size)!=expected:
                raise RuntimeError("ZIP file digest mismatch")
    if pending or directories:
        raise RuntimeError("missing ZIP output")

    schema="flitzfs.windows-cmake-files.v1"
    digest=hashlib.sha256((schema+"\n").encode("ascii"))
    for name in sorted(files):
        row=[name.removeprefix(prefix+"/"),*files[name]]
        digest.update((json.dumps(row,separators=(",",":"))+"\n").encode("ascii"))
    return dict(schema=schema,sha256=digest.hexdigest())

def extract_zip(archive,destination):
    with zipfile.ZipFile(archive) as package:
        entries={}
        for item in package.infolist():
            name=archive_name(item.filename)
            if not name:
                if not item.is_dir():
                    raise RuntimeError("empty ZIP file name")
                continue
            mode=item.external_attr>>16
            if stat.S_ISLNK(mode) or (stat.S_IFMT(mode) not in (0,stat.S_IFREG,stat.S_IFDIR)):
                raise RuntimeError("unexpected ZIP special member")
            if name in entries or len(entries)>=MAX_ENTRIES:
                raise RuntimeError("duplicate/too many ZIP entries")
            entries[name]=dict(kind="dir" if item.is_dir() else "file",size=item.file_size,mode=mode)
        prefix=prefix_of(entries);selected,total=choose(entries,prefix,"cmake")
        if not selected or len(selected)!=sum(item["kind"]=="file" for item in entries.values()):
            raise RuntimeError("incomplete ZIP file selection")
        if shutil.disk_usage(destination.parent).free<total+4*GIB:
            raise RuntimeError("insufficient ZIP extraction reserve")
        destination.mkdir()
        files={}
        for item in package.infolist():
            name=archive_name(item.filename)
            if name in selected:
                with package.open(item) as source:
                    member=hashlib.sha256()
                    copy_exact(source,destination/name,item.file_size,entries[name]["mode"],digest=member)
                files[name]=(item.file_size,member.hexdigest())
    return destination/prefix,dict(archive_entries=len(entries),extracted_files=len(selected),
        extracted_bytes=total,package_prefix=prefix,windows_cmake_files=zip_inventory(destination,prefix,files))

def tool_version(path,expected):
    result=subprocess.run([str(path),"--version"],capture_output=True,text=True,timeout=15,check=True)
    text=result.stdout[:4096]
    if expected not in text.splitlines()[0]:
        raise RuntimeError("staged build-tool version mismatch")
    return text.splitlines()[0]

def public_provision_receipt(tool,system,commit,python_version,versions,download,details):
    """Project verified evidence into an explicit public schema, never runner routing."""
    def require(ok):
        if not ok:
            raise RuntimeError("invalid public tool evidence")

    def count(source,key,minimum,maximum):
        value=source.get(key)
        require(type(value) is int and minimum<=value<=maximum)
        return value

    key=(tool,system)
    require(key in ARTIFACTS)
    version,url,size,digest=ARTIFACTS[key]
    require((download.get("url"),download.get("bytes"),download.get("sha256"))==(url,size,digest))
    require(isinstance(commit,str) and re.fullmatch(r"[a-f0-9]{40}",commit))
    require(type(python_version) is tuple and len(python_version)==3 and
        all(type(part) is int and 0<=part<=999 for part in python_version) and python_version[:2]>=(3,14))
    roles=("cmake","ctest") if tool=="cmake" else ("clang","clang++","ld.lld")
    require(type(versions) is dict and set(versions)==set(roles) and
        all(type(banner) is str and banner for banner in versions.values()))
    entries=count(details,"archive_entries",1,MAX_ENTRIES)
    extracted=count(details,"extracted_bytes",1,512*MIB if tool=="cmake" else MAX_SELECTED)
    public=dict(schema="flitzfs.hosted-tool-provision.public.v1",outcome="stock-pinned-provisioning-shape",
        commit=commit,tool=tool,platform=system,architecture="x86_64",
        python=".".join(map(str,python_version)),version=version,asset=url.rsplit("/",1)[1],
        archiveBytes=size,archiveSha256=digest,attempts=count(download,"download_attempts",1,DOWNLOAD_ATTEMPTS),
        archiveEntries=entries,extractedFiles=count(details,"extracted_files",1,entries),extractedBytes=extracted,
        roles=list(roles),publisherAuthentication="not_proven_by_stock_receipt")
    if system=="win32":
        inventory=details.get("windows_cmake_files")
        require(type(inventory) is dict and set(inventory)=={"schema","sha256"} and
            inventory["schema"]=="flitzfs.windows-cmake-files.v1" and isinstance(inventory["sha256"],str) and
            re.fullmatch(r"[a-f0-9]{64}",inventory["sha256"]))
        public["inventory"]=dict(schema="flitzfs.windows-cmake-files.v1",sha256=inventory["sha256"],
            independentDigestCompared=False)
    else:
        public["expandedBytes"]=count(details,"archive_expanded_bytes",extracted,MAX_EXPANDED)
        if tool=="llvm":
            public["decoderCapBytes"]=count(details,"decoder_window_cap_bytes",MAX_TOOL_WINDOW,MAX_TOOL_WINDOW)
            public["decoderWindowBytes"]=count(details,"decoder_window_bytes",1,MAX_TOOL_WINDOW)
    return public

class ToolRunnerRoutingError(RuntimeError):
    """An expected failure to update the workflow control channels."""

def main():
    hosted()
    parser=argparse.ArgumentParser();parser.add_argument("tool",choices=("cmake","llvm"));args=parser.parse_args()
    key=(args.tool,sys.platform)
    if key not in ARTIFACTS:
        raise RuntimeError("unsupported tool/platform combination")
    version,url,size,digest=ARTIFACTS[key]
    temporary=Path(os.environ.get("RUNNER_TEMP",tempfile.gettempdir())).resolve(strict=True)
    required=10*GIB if args.tool=="llvm" else 5*GIB
    if shutil.disk_usage(temporary).free<required:
        raise RuntimeError("insufficient verified provisioning headroom")
    root=Path(tempfile.mkdtemp(prefix="flitzfs-tool-"+args.tool+"-",dir=temporary)).resolve()
    if not root.is_relative_to(temporary) or any(c in str(root) for c in ("\n","\r")):
        raise RuntimeError("fresh private fixture scope invalid")
    archive=root/("package.zip" if sys.platform=="win32" else "package.tar")
    archive,receipt=download_with_retry(url,archive,size,digest)
    if sys.platform=="win32":
        tools,details=extract_pinned_zip(archive,root/"unpacked",size,digest)
    else:
        tools,details=extract_tar(archive,root/"unpacked",args.tool)
    binary=tools/"bin"
    names=("cmake","ctest") if args.tool=="cmake" else ("clang","clang++","ld.lld")
    versions={}
    for name in names:
        path=binary/(name+(".exe" if sys.platform=="win32" else ""))
        if not path.resolve().is_relative_to(root) or not path.is_file():
            raise RuntimeError("required staged tool missing/outside fixture")
        versions[name]=tool_version(path,version)
    commit=os.environ.get("GITHUB_SHA") or subprocess.run(
        ["git","-C",str(Path(__file__).resolve().parents[2]),"rev-parse","HEAD"],
        check=True,capture_output=True,text=True,timeout=10).stdout.strip()
    if not re.fullmatch(r"[0-9a-f]{40}",commit):
        raise RuntimeError("exact source commit required")
    public=public_provision_receipt(args.tool,sys.platform,commit,tuple(sys.version_info[:3]),versions,receipt,details)
    # Tool locations are private to the runner control-file transport below.
    try:
        if os.environ.get("GITHUB_PATH"):
            with Path(os.environ["GITHUB_PATH"]).open("a",encoding="utf-8") as output:
                output.write(str(binary)+"\n")
        if os.environ.get("GITHUB_ENV"):
            with Path(os.environ["GITHUB_ENV"]).open("a",encoding="utf-8") as output:
                output.write("FLITZFS_"+args.tool.upper()+"_ROOT="+str(tools)+"\n")
                if args.tool=="llvm":
                    output.write("CC="+str(binary/"clang")+"\nCXX="+str(binary/"clang++")+"\n")
    except OSError:
        raise ToolRunnerRoutingError from None
    path=temporary/("flitzfs-"+args.tool+"-provision.json")
    with path.open("x",encoding="utf-8") as output:
        json.dump(public,output,indent=2);output.write("\n")
    print(json.dumps(public))

def cli_entrypoint():
    try:
        main()
    except ToolRunnerRoutingError:
        print("tool runner routing unavailable",file=sys.stderr)
        return 1
    return 0

if __name__=="__main__":
    raise SystemExit(cli_entrypoint())
