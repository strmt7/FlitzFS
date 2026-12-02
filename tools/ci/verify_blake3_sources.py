#!/usr/bin/env python3
"""Bind compiled digest source and known-answer vectors to reviewed upstream bytes."""
import hashlib
import json
from pathlib import Path
import subprocess

# Pin the canonical publisher identity and inventory without restating the manifest.
REVIEWED_MANIFEST_SHA256 = "fbd37f5c21908411b9aa9c27d120e7644f61b011fefb4905b112d01aad6885a2"
root = Path(__file__).resolve().parents[2]
manifest = json.loads((root / "third_party/blake3/provenance.json").read_text(encoding="utf-8"))
identity = {key: manifest[key] for key in ("schema", "repository", "tag", "commit", "files")}
canonical = json.dumps(identity, sort_keys=True, separators=(",", ":")).encode("utf-8")
if hashlib.sha256(canonical).hexdigest() != REVIEWED_MANIFEST_SHA256:
    raise RuntimeError("Unreviewed digest source identity or inventory")
for entry in manifest["files"]:
    path=entry["path"]
    data=subprocess.run(["git","-C",str(root),"show","HEAD:"+path],
                        check=True,capture_output=True,timeout=5).stdout
    if (root/path).read_bytes().replace(b"\r\n",b"\n")!=data:
        raise RuntimeError("Compiled source differs from pinned Git bytes: "+path)
    digest=hashlib.sha1(b"blob "+str(len(data)).encode()+b"\0"+data).hexdigest()
    if digest!=entry["git_blob"]:
        raise RuntimeError("Vendored source differs from upstream: "+path)
vectors=json.loads((root/"third_party/blake3/test_vectors/test_vectors.json").read_text(encoding="utf-8"))
expected="#pragma once\n#include <array>\n#include <cstddef>\nnamespace digest_vectors {\nstruct Case {std::size_t bytes;const char* hex;};\ninline constexpr std::array<Case,35> cases{{\n"
expected+="\n".join('  {'+str(case["input_len"])+',"'+case["hash"][:64]+'"},' for case in vectors["cases"])
expected+="\n}};\n}\n"
if (root/"tests/blake3_vectors.hpp").read_text(encoding="utf-8")!=expected:
    raise RuntimeError("Known-answer fixture differs from upstream vectors")
print(json.dumps({"commit":manifest["commit"],"unmodified_files":len(manifest["files"]),"known_vectors":len(vectors["cases"])}))
