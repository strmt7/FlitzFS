#!/usr/bin/env python3
"""Capture official dependency releases and installed build tools off-host."""
import argparse
import datetime
import hashlib
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys
import time
import urllib.error
import urllib.parse
import urllib.request
from prepare_hosted_tools import ARTIFACTS
from hosted_semantic import SOURCE_COMMIT as SEMANTIC_COMMIT, VERSION as SEMANTIC_VERSION, WHEEL_BYTES, WHEEL_URL, WHEEL_SHA

REPO="strmt7/FlitzFS"
PINS=(
    ("cocoindex-io/cocoindex-code","v"+SEMANTIC_VERSION,SEMANTIC_COMMIT),
    ("meta/zstd","v1.6.0","916e8e70b33317d469a41ee837e47317807815c8"),
    ("lz4/lz4","v1.11.1","aa4647fad575d01a874aaaadcdbe8e6a40e072f5"),
    ("BLAKE3-team/BLAKE3","1.8.9","3d2992d47ca48a023da9f20dd458d1dadc3ab895"),
    ("winfsp/winfsp",None,None),
    ("actions/checkout","v7.0.1","3d3c42e5aac5ba805825da76410c181273ba90b1"),
    ("actions/setup-python","v7.1.0","6d4fd22b20465ccc0f7354476588e8df7c9ca0e0"),
    ("actions/upload-artifact","v7.0.2","cf430e030ddbb5b0abf93d22962f4752f3646cd9"),
)
class Capture:
    def __init__(self,root):
        self.root=root;self.receipts=[];self.end=time.monotonic()+180
        self.token=os.environ.get("GH_TOKEN")
    def api(self,path):
        if time.monotonic()>self.end:
            raise TimeoutError("dependency audit time budget")
        url="https://api.github.com/"+path
        if not path.startswith(("repos/","repositories/")) or "\n" in path:
            raise RuntimeError("unsupported API scope")
        headers={"Accept":"application/vnd.github+json","X-GitHub-Api-Version":"2022-11-28",
                 "User-Agent":"FlitzFS-hosted-dependency-audit"}
        if self.token:
            headers["Authorization"]="Bearer "+self.token
        request=urllib.request.Request(url,headers=headers)
        try:
            response=urllib.request.urlopen(request,timeout=15)
        except urllib.error.HTTPError as error:
            response=error
        with response:
            status=response.status
            body=response.read(1024*1024+1)
            link=response.headers.get("Link","")
        if len(body)>1024*1024:
            raise RuntimeError("dependency API response budget")
        name="api-"+str(len(self.receipts)+1)+".json"
        (self.root/name).write_bytes(body)
        self.receipts.append(dict(url=url,status=status,native_file=name,
            sha256=hashlib.sha256(body).hexdigest(),
            captured_utc=datetime.datetime.now(datetime.timezone.utc).isoformat()))
        (self.root/"receipts.json").write_text(json.dumps(self.receipts,indent=2)+"\n",encoding="utf-8")
        return status,json.loads(body),link
    def tag(self,repo,tag):
        path="repos/"+repo+"/git/ref/tags/"+urllib.parse.quote(tag,safe="")
        for _ in range(3):
            status,value,_=self.api(path)
            if status!=200:
                return None
            item=value["object"]
            if item["type"]=="commit":
                return item["sha"]
            if item["type"]!="tag":
                return None
            path="repos/"+repo+"/git/tags/"+item["sha"]
        raise RuntimeError("annotated tag depth budget")

def command_version(command):
    path=shutil.which(command)
    if not path:
        return None
    result=subprocess.run([path,"--version"],capture_output=True,text=True,timeout=5,check=True)
    return result.stdout[:4096].splitlines()[:3]

def main():
    parser=argparse.ArgumentParser();parser.add_argument("--output",type=Path,required=True)
    args=parser.parse_args();root=args.output.resolve()
    temporary=Path(os.environ["RUNNER_TEMP"]).resolve()
    if not root.is_relative_to(temporary) or root==temporary or shutil.disk_usage(temporary).free<4*1024**3:
        raise RuntimeError("fresh bounded hosted output/headroom required")
    root.mkdir(exist_ok=False)
    capture=Capture(root);rows=[]
    for repo,declared,pin in PINS:
        status,value,_=capture.api("repos/"+repo+"/releases/latest")
        if status!=200 or value.get("prerelease") or value.get("draft"):
            raise RuntimeError("official stable release unavailable: "+repo)
        if repo=="winfsp/winfsp":
            recipe=json.loads((Path(__file__).resolve().parents[1]/"winfsp-sdk-lock.json").read_text(encoding="utf-8"))
            declared=recipe["tag"];pin=recipe["source_commit"]
            stable=value["tag_name"]
            selected_status,selected,_=capture.api("repos/"+repo+"/releases/tags/"+declared)
            newest_status,releases,_=capture.api("repos/"+repo+"/releases?per_page=10")
            if selected_status!=200 or newest_status!=200 or selected.get("draft") or not isinstance(releases,list):
                raise RuntimeError("source-bound security-fix driver candidate unavailable")
            eligible=[release for release in releases if not release.get("draft")]
            if not eligible:
                raise RuntimeError("driver release inventory is empty")
            newest=max(eligible,key=lambda release:release["published_at"])
            resolved=capture.tag(repo,declared)
            asset=next((a for a in selected["assets"] if a["browser_download_url"]==recipe["url"]),None)
            if recipe["repository"]!=repo or asset is None or asset["size"]!=recipe["bytes"] or asset.get("digest")!="sha256:"+recipe["sha256"]:
                raise RuntimeError("driver package differs from official source-bound asset")
            if selected["prerelease"]!=recipe["prerelease"]:
                raise RuntimeError("driver release channel differs from declared candidate")
            rows.append(dict(repository=repo,declared_tag=declared,declared_commit=pin,
                latest_stable=stable,latest_available=newest["tag_name"],latest_commit=resolved,
                current=declared==newest["tag_name"] and pin==resolved,
                selected_prerelease=selected["prerelease"],release_url=selected["html_url"],
                published_at=selected["published_at"],policy=recipe["policy"],
                official_asset=dict(url=recipe["url"],bytes=recipe["bytes"],sha256=recipe["sha256"]),
                release_inventory=[dict(tag=r["tag_name"],prerelease=r["prerelease"],published=r["published_at"])
                                   for r in eligible]))
            continue
        tag=value["tag_name"];resolved=capture.tag(repo,tag)
        rows.append(dict(repository=repo,declared_tag=declared,latest_stable=tag,
            declared_commit=pin,latest_commit=resolved,
            current=tag==declared and (pin is None or pin==resolved),
            release_url=value["html_url"],published_at=value["published_at"]))
        if repo=="cocoindex-io/cocoindex-code":
            asset=next((a for a in value["assets"] if a["browser_download_url"]==WHEEL_URL),None)
            if asset is None or asset["size"]!=WHEEL_BYTES or asset.get("digest")!="sha256:"+WHEEL_SHA:
                raise RuntimeError("semantic provider wheel differs from official latest release identity")
            rows[-1]["official_wheel"]=dict(url=WHEEL_URL,bytes=asset["size"],sha256=WHEEL_SHA)
    tools={}
    for repo in ("Kitware/CMake","llvm/llvm-project"):
        status,value,_=capture.api("repos/"+repo+"/releases/latest")
        if status!=200 or value.get("prerelease") or value.get("draft"):
            raise RuntimeError(f"official stable build-tool release unavailable for {repo}")
        release_tag=value["tag_name"]
        tools[repo]=dict(latest_stable=release_tag,release_url=value["html_url"])
        tool="cmake" if repo=="Kitware/CMake" else "llvm"
        for (kind,platform),artifact in ARTIFACTS.items():
            if kind!=tool:
                continue
            artifact_version,url,size,digest=artifact
            asset=next((a for a in value["assets"] if a["browser_download_url"]==url),None)
            if asset is None or asset["size"]!=size or asset.get("digest")!="sha256:"+digest:
                raise RuntimeError(f"{repo} {platform} artifact pin {artifact_version} "
                                   f"differs from official release {release_tag}")
            if release_tag not in ("v"+artifact_version,"llvmorg-"+artifact_version):
                raise RuntimeError(f"{repo} {platform} staged version {artifact_version} "
                                   f"differs from official release {release_tag}")
    report=dict(experimental=True,commit=os.environ["GITHUB_SHA"],
        scope="Known native dependency pins and Actions; installed-tool inventory. Dependabot is checked separately in authenticated GitHub Security UI.",
        dependencies=rows,build_tool_releases=tools,
        installed=dict(python=sys.version,cmake=command_version("cmake"),ctest=command_version("ctest"),clang=command_version("clang++")),
        declared_tool_work_remaining=dict(reviewed_research_python="3.13",
            note="Research-provider lock/runtime freshness and broader portability qualification remain open"),
        dependabot=dict(scope="Not queried by this workflow; authenticated GitHub Security UI is authoritative"),
        native_api_receipts=capture.receipts)
    (root/"audit.json").write_text(json.dumps(report,indent=2)+"\n",encoding="utf-8")
    print(json.dumps(dict(commit=report["commit"],pins_current=all(x["current"] for x in rows),
        build_tools=tools,installed=report["installed"],
        outdated_pins=[dict(repository=row["repository"],declared_tag=row["declared_tag"],
            latest_available=row.get("latest_available",row["latest_stable"]),
            declared_commit=row["declared_commit"],latest_commit=row["latest_commit"])
            for row in rows if not row["current"]])))
    if not all(row["current"] for row in rows):
        raise RuntimeError("Dependency/action pin is behind its declared current-release policy or tag identity differs")
if __name__=="__main__":
    main()
