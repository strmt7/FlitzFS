"""Read-only, release-selected OSV input visibility. Not an OSV scan or an SBOM.

Filesystem/manifest declarations are not dependencies actually linked into the
recipient. No network, scanner, online C/C++ detection, upload, or workflow action.
"""
import argparse
import hashlib
import json
import os
import re
import selectors
import subprocess
import time
from pathlib import Path

PROFILES={"FlitzFS":"sha1","FlitzRAM":"sha256"}
DOC_LOCKS={
    "conan.lock":"Conan", "package_config.json":"Dart", "pubspec.lock":"Dart",
    "mix.lock":"Hex", "go.mod":"Go", "cabal.project.freeze":"Haskell",
    "stack.yaml.lock":"Haskell", "buildscript-gradle.lockfile":"Maven",
    "gradle.lockfile":"Maven", "pom.xml":"Maven", "bun.lock":"npm",
    "package-lock.json":"npm", "pnpm-lock.yaml":"npm", "yarn.lock":"npm",
    "packages.config":"NuGet", "packages.lock.json":"NuGet",
    "composer.lock":"Packagist", "Pipfile.lock":"PyPI", "poetry.lock":"PyPI",
    "requirements.txt":"PyPI", "pdm.lock":"PyPI", "pylock.toml":"PyPI",
    "uv.lock":"PyPI", "renv.lock":"CRAN", "Gemfile.lock":"RubyGems",
    "gems.locked":"RubyGems", "Cargo.lock":"crates.io",
}
REQUIRED={
    "FlitzFS":{"CMakeLists.txt","third_party/blake3/provenance.json",
               "tools/cocoindex-code-lock.json","tools/rocm-sdk-lock.json",
               "tools/winfsp-sdk-lock.json","tools/winfsp-stable-sdk-lock.json",
               "tools/winfsp-retirement-sdk-lock.json"},
    "FlitzRAM":{"RELEASE-DEPENDENCIES.md","tools/Test-OwnedBufferControls.ps1"},
}
TREE_CAP=4*1024*1024
MAX_FILES=12_000
META_CAP=4096
CHUNK_BYTES=64*1024
GIT_TIMEOUT=8.0
CLEANUP_TIMEOUT=2.0

class Hold(ValueError):pass
def stop(k):raise Hold(k)
def digest(b):return hashlib.sha256(b).hexdigest()
def git_id(s,len_):return type(s) is str and len(s)==len_ and re.fullmatch(r"[a-f0-9]+",s) is not None and s!="0"*len_
def stable(x):return json.dumps(x,ensure_ascii=True,separators=(",",":"),sort_keys=True).encode("ascii")
def valid_path(s):
    return (type(s) is str and bool(s) and len(s)<=512 and "\\" not in s
            and all(part not in ("",".","..") for part in s.split("/"))
            and not any(ord(t)<32 or ord(t)==127 for t in s))

def decode_tree(tree,width):
    if type(tree) is not bytes or not 1<=len(tree)<=TREE_CAP or not tree.endswith(b"\0"):stop("malformed-git-tree")
    rows={}
    for raw in tree[:-1].split(b"\0"):
        try:
            head,path=raw.decode("utf8","strict").split("\t")
            mode,kind,oid,bytes_=head.split()
        except (ValueError,UnicodeError):stop("malformed-git-tree")
        if not valid_path(path) or not git_id(oid,width) or path in rows or len(rows)>=MAX_FILES:stop("unqualified-tree-entry")
        if (mode,kind)==("160000","commit") and bytes_=="-":size=None
        elif (mode,kind) in {("100644","blob"),("100755","blob"),("120000","blob")} and re.fullmatch(r"0|[1-9][0-9]{0,12}",bytes_):
            size=int(bytes_)
        else:stop("unqualified-tree-entry")
        rows[path]=(kind,mode,oid,size)
    return rows

def declared_kind(path):
    name=path.rsplit("/",1)[-1]
    if path.endswith("/gradle/verification-metadata.xml") or path=="gradle/verification-metadata.xml":return "Maven"
    if name=="deps.json" or name.endswith(".deps.json"):return "NuGet"
    return DOC_LOCKS.get(name)

def source_visibility(project,commit,tree_oid,object_format,tree_data):
    if type(project) is not str or PROFILES.get(project)!=object_format:stop("wrong-repository-or-object-format")
    width=40 if object_format=="sha1" else 64
    if not git_id(commit,width) or not git_id(tree_oid,width):stop("wrong-release-source")
    rows=decode_tree(tree_data,width)
    if not all(p in rows and rows[p][1] in ("100644","100755") and rows[p][3]>0 for p in REQUIRED[project]):
        stop("required-project-profile-changed")
    known={};source_review=[];unbound_shaped=[];controls=[];links=0;vendor_symlinks=0
    for p,(kind,mode,oid,sz) in rows.items():
        name=p.rsplit("/",1)[-1]
        if kind=="commit":links+=1;continue
        family=declared_kind(p)
        if family and (mode not in ("100644","100755") or sz==0):unbound_shaped.append(p)
        elif family:known.setdefault(family,[]).append((p,oid,sz))
        elif (name=="osv-scanner.json" or name=="osv-scanner-custom.json"
              or name.startswith("requirements") and name.endswith(".txt")
              or name in ("package.json","pyproject.toml","vcpkg.json")
              or name.lower().endswith((".cdx.json",".spdx.json"))):unbound_shaped.append(p)
        if name=="osv-scanner.toml":controls.append((p,oid))
        if p.startswith("third_party/") and name.lower().endswith((".c",".cc",".cpp",".cxx",".h",".hh",".hpp",".hxx",".asm",".s",".hip",".cu",".cuh")):
            if mode=="120000":vendor_symlinks+=1
            else:source_review.append((p,oid))
    custom=sorted(p for p in REQUIRED[project] if p.startswith("tools/") and p.endswith("-lock.json"))
    findings_profile={
        "profile":"flitz.osv-release-inputs/1","source_observation":"tracked-source-declarations-only",
        "project":project,"commit_git_oid":commit,"tree_git_oid":tree_oid,"object_format":object_format,
        "tracked_entries":len(rows),"gitlinks":links,
        "manifest_profile":{"status":"candidates-unassessed" if known else ("unqualified-inputs-need-review" if unbound_shaped else "not-applicable-to-recognized-direct-manifest-profile"),
                            "ecosystem_path_counts":{k:len(v) for k,v in sorted(known.items())},
                            "unqualified_manifest_shapes":len(unbound_shaped),
                            "raw_roster_sha256":digest(stable(known))},
        "local_config_count":len(controls),
        "native":{"status":"requires-independent-dependency-evidence" if source_review or links or vendor_symlinks or project=="FlitzFS" else "no-vendor-tree-in-this-profile",
                  "vendored_code_path_count":len(source_review),"unqualified_vendor_symlinks":vendor_symlinks,
                  "vendor_roster_sha256":digest(stable(sorted(source_review))),
                  "custom_sdk_or_tool_locks":len(custom),"custom_lock_roster_sha256":digest(stable([(p,rows[p][2]) for p in custom]))},
        "provider":{"advisories":"not-queried","finding_count":None,"coverage":"unassessed"},
        "recipient":{"state":"not-designated-by-this-capture"},"release_authorized":False,
    }
    return findings_profile

def offline_observation(*,exit_code,offline,approved_actor,approved_db,fresh_db,complete_inventory,expected_identities,seen_identities,raw_count):
    """Classify a normalized offline result; caller owns independent authentication.

    Booleans are *not* an approval mechanism. Intended for trusted producer adapter
    testing; no external input or action may self-qualify from this helper.
    """
    holds=set()
    if type(exit_code) is not int:holds.add("wrong-exit-kind")
    elif exit_code==128:holds.add("no-packages-selected")
    elif exit_code not in (0,1):holds.add("scanner-error")
    if offline is not True:holds.add("offline-route-unverified")
    if approved_actor is not True:holds.add("scanner-unqualified")
    if approved_db is not True or fresh_db is not True:holds.add("database-unqualified-or-stale")
    if complete_inventory is not True:holds.add("inventory-incomplete")
    a,b=expected_identities,seen_identities
    valid=all(type(s) is set and all(type(k) is str and k for k in s) for s in (a,b))
    if not valid or not a or a!=b:holds.add("package-scope-missing-or-different")
    if type(raw_count) is not int or raw_count<0:holds.add("invalid-count")
    elif exit_code in (0,1) and (exit_code==0)!=(raw_count==0):holds.add("exit-body-contradiction")
    # Keep known counts only when the exact corpus and trust context were admitted.
    open_count=raw_count if not holds else None
    if type(raw_count) is int and raw_count>0:holds.add("open-signal-needs-review")
    return {"state":"held" if holds else "scoped-offline-observation","reasons":sorted(holds),
            "observed_open":open_count,"unattributed_signals":raw_count if open_count is None and type(raw_count) is int and raw_count>0 else 0,
            "release_authorized":False}

def bounded_output(argv, *, cwd, env, cap, timeout):
    """Read POSIX pipe with one wall deadline. Never hand partial bytes to the caller."""
    if type(cap) is not int or not 1<=cap<=TREE_CAP or not 0<timeout<=GIT_TIMEOUT:
        stop("invalid-git-output-budget")
    deadline=time.monotonic()+timeout
    child=subprocess.Popen(argv,cwd=cwd,env=env,stdin=subprocess.DEVNULL,
                           stdout=subprocess.PIPE,stderr=subprocess.DEVNULL)
    try:
        fd=child.stdout.fileno()
        data=bytearray()
        with selectors.DefaultSelector() as selector:
            selector.register(fd,selectors.EVENT_READ)
            while True:
                remaining=deadline-time.monotonic()
                if remaining<=0 or not selector.select(remaining):
                    stop("git-stdout-timeout")
                # Permit just one extra byte to distinguish exact-cap EOF from overflow.
                chunk=os.read(fd,min(CHUNK_BYTES,cap+1-len(data)))
                if not chunk:
                    break
                if len(chunk)>cap-len(data):
                    stop("git-stdout-budget-exceeded")
                data.extend(chunk)
        remaining=deadline-time.monotonic()
        if remaining<=0:
            stop("git-stdout-timeout")
        try:
            rc=child.wait(timeout=remaining)
        except subprocess.TimeoutExpired:
            stop("git-stdout-timeout")
        if rc!=0:
            stop("git-command-failed")
        return bytes(data)
    finally:
        try:
            child.stdout.close()
        finally:
            # Arrest and reap exactly the process we started, even after EOF/timeout.
            if child.poll() is None:
                try:
                    child.kill()
                except ProcessLookupError:
                    pass
            try:
                child.wait(timeout=CLEANUP_TIMEOUT)
            except subprocess.TimeoutExpired:
                stop("git-child-retirement-failed")


def capture_exact_source(project, expected_source, root, read_git):
    """Bind the requested HEAD once, then use only full immutable object IDs."""
    fmt_expected=PROFILES[project]
    width=40 if fmt_expected=="sha1" else 64
    if not git_id(expected_source,width):
        stop("wrong-release-source")
    shown=read_git(("rev-parse","--show-toplevel"),META_CAP)
    if Path(shown.decode("utf-8").rstrip("\n")).resolve()!=root:
        stop("wrong-checkout-root")
    head=read_git(("rev-parse","--verify","HEAD"),META_CAP).decode("ascii").strip()
    if expected_source!=head:
        stop("wrong-release-source")
    fmt=read_git(("rev-parse","--show-object-format=storage"),META_CAP).decode("ascii").strip()
    if fmt!=fmt_expected:
        stop("wrong-repository-or-object-format")
    oid=read_git(("rev-parse","--verify",f"{head}^{{tree}}"),META_CAP).decode("ascii").strip()
    if not git_id(oid,width):
        stop("wrong-release-source")
    entries=read_git(("ls-tree","-r","-l","-z","--full-tree",oid),TREE_CAP)
    return source_visibility(project,head,oid,fmt,entries)


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--project",choices=tuple(PROFILES),required=True)
    parser.add_argument("--expected-source",required=True)
    args=parser.parse_args()
    if os.name!="posix":
        stop("posix-git-required")
    root=Path.cwd().resolve()
    env={"PATH":"/usr/bin:/bin","LC_ALL":"C","GIT_CONFIG_GLOBAL":"/dev/null","GIT_CONFIG_NOSYSTEM":"1",
         "GIT_NO_REPLACE_OBJECTS":"1","GIT_NO_LAZY_FETCH":"1","GIT_TERMINAL_PROMPT":"0","GIT_OPTIONAL_LOCKS":"0"}
    def git(words, cap):
        return bounded_output(["/usr/bin/git",*words],cwd=root,env=env,cap=cap,timeout=GIT_TIMEOUT)
    p=capture_exact_source(args.project,args.expected_source,root,git)
    print(json.dumps(p,sort_keys=True,separators=(",",":")))


if __name__=="__main__":
    try:main()
    except (OSError,ValueError,UnicodeError,subprocess.SubprocessError) as error:
        print(json.dumps({"state":"held","reason":str(error) if isinstance(error,Hold) else "source-capture-unavailable",
                          "finding_count":None,"release_authorized":False}))
        raise SystemExit(7) from None
