#!/usr/bin/env python3
"""Directed pure observer controls over complete prior authored V50d captures.
No product, codec, child process, network or filesystem mutation.
"""
import hashlib, json, os, pathlib, re, stat, struct, sys, types
P=pathlib.Path
assert len(sys.argv)==3 and sys.flags.isolated and sys.flags.no_site and sys.flags.dont_write_bytecode and not sys.flags.optimize
def meta(b):
    return {"bytes":len(b),"sha256":hashlib.sha256(b).hexdigest(),
            "git":hashlib.sha1(b"blob "+str(len(b)).encode()+b"\0"+b, usedforsecurity=False).hexdigest()}
def read(p,limit=16*1024*1024):
    assert p.is_absolute() and p.resolve(strict=True)==p
    a=p.lstat();assert stat.S_ISREG(a.st_mode) and a.st_size<=limit
    def st(x):return (x.st_dev,x.st_ino,x.st_mode,x.st_size,x.st_mtime_ns,x.st_ctime_ns)
    fd=os.open(p,os.O_RDONLY|os.O_NOFOLLOW)
    with os.fdopen(fd,"rb") as f:
        assert st(os.fstat(f.fileno()))==st(a);body=f.read(a.st_size+1)
        assert st(os.fstat(f.fileno()))==st(a)
    assert len(body)==a.st_size and st(p.lstat())==st(a)
    return body
def fixed(p,r):
    body=read(p);assert meta(body)=={k:r[k] for k in ("bytes","sha256","git")}
    if "path" in r:assert str(p)==r["path"]
    return body
def no_external(event,args):
    if event.startswith(("socket.","ctypes.")) or event in ("subprocess.Popen","os.system","os.posix_spawn"):
        raise ValueError("observer pure external operation refusal")
sys.addaudithook(no_external)
planpath=P(sys.argv[2]);payload=read(planpath,1048576);plan=json.loads(payload)
assert plan["schema"]=="flitzfs-legacy-cross-pure/1"
observer=P(sys.argv[1]);body=fixed(observer,plan["observer"])
M=types.ModuleType("exact_cross_observer_pure");exec(compile(body,str(observer),"exec",dont_inherit=True,optimize=0),M.__dict__)
raws={k:fixed(P(r["path"]),r) for k,r in plan["sameFormatAndConversion"].items()}
assert set(raws)=={"raw-on","raw-off","automatic-on","convert-raw-on","convert-raw-off","convert-automatic-on"}
parsed={k:M.parse(raws[k],"automatic" if k=="automatic-on" else "raw") for k in ("raw-on","raw-off","automatic-on")}
conversions={k:M.conversion_parse(raws[k],"automatic" if "automatic" in k else "raw") for k in ("convert-raw-on","convert-raw-off","convert-automatic-on")}
assert parsed["raw-on"]==parsed["raw-off"] and conversions["convert-raw-on"]==conversions["convert-raw-off"]
packets={};receivers={};wire={}
for policy in ("raw","automatic"):
    for origin in ("flat","paged"):
        key=policy+"-"+origin;r=plan["packets"][key]
        raw=fixed(P(r["path"]),r);wire[key]=raw
        packet=M.checked_packet(raw,origin,policy,conversions,parsed);packets[key]=packet
        for arm in ("on","off"):
            k=key+"-"+arm;ref=plan["receivers"][k];raw=fixed(P(ref["path"]),ref)
            receivers[k]=M.parse_receiver(raw,origin,policy,arm,packet,raws,parsed)
assert len(packets)==4 and len(receivers)==8
assert sum(int(r["whole"]["direct_ok"]) for r in receivers.values())==28 and sum(int(r["whole"]["direct_refused"]) for r in receivers.values())==4
def refused(fn):
    try:fn()
    except (AssertionError,ValueError,UnicodeError,struct.error):return
    raise AssertionError("directed observer mutation unexpectedly admitted")
base=wire["raw-flat"];packet=bytes.fromhex(base[:-1].decode("ascii"))
def encode(b):return b.hex().encode("ascii")+b"\n"
def mutate(p,offset,b):
    assert offset+len(b)<=len(p);return p[:offset]+b+p[offset+len(b):]
# Independent syntax/geometry mutations. The final BLAKE3 trailer is
# deliberately opaque to this Python parser, not replaced by a fake hash.
# Authentic C++ packet custody is independently required by the actual actor.
packet_neg=(b"GG\n",b"0\n",base[:-1]+b"x",base+b"\n",
            encode(mutate(packet,0,b"BADMAGIC")),encode(mutate(packet,8,struct.pack("<I",2))),
            encode(mutate(packet,12,struct.pack("<I",1))),encode(mutate(packet,16,struct.pack("<I",1))),
            encode(mutate(packet,20,struct.pack("<I",3))),encode(mutate(packet,24,b"\xff")),
            encode(mutate(packet,56,struct.pack("<Q",0))),encode(mutate(packet,96,struct.pack("<Q",2**63))),
            encode(mutate(packet,104,struct.pack("<Q",0))),encode(mutate(packet,112,struct.pack("<Q",1))),
            encode(mutate(packet,120,struct.pack("<Q",1))))
for bad in packet_neg:refused(lambda b=bad:M.checked_packet(b,"flat","raw",conversions,parsed))
at=128+packets["raw-flat"]["geometry"]["head"]+packets["raw-flat"]["geometry"]["image"]
# First actual selected row starts at this exact geometry. Exercise
# selected id, logical size, range count, reserved byte and physical slice.
row_neg=(encode(mutate(packet,at+8,struct.pack("<Q",0))),
         encode(mutate(packet,at+24,struct.pack("<I",0))),
         encode(mutate(packet,at+36,struct.pack("<I",0))),
         encode(mutate(packet,at+48,struct.pack("<Q",1))),
         encode(mutate(packet,at+64,struct.pack("<Q",2**63))))
for bad in row_neg:refused(lambda b=bad:M.checked_packet(b,"flat","raw",conversions,parsed))
trailer=bytearray(packet);trailer[-1]^=1
changed=M.checked_packet(encode(trailer),"flat","raw",conversions,parsed)
assert changed["packet_digest_claimed"]!=packets["raw-flat"]["packet_digest_claimed"] and changed["rows"]==packets["raw-flat"]["rows"]
# The raw-frame hash differs; no claim that the Python observer authenticates
# the trailer. The real C++ negative path must independently reject it.
assert changed["core"]!=packets["raw-flat"]["core"]
ref=plan["receivers"]["automatic-flat-off"];raw=fixed(P(ref["path"]),ref)
lines=raw.decode("ascii").splitlines();assert len(lines)==5
def text(xs):return ("\n".join(xs)+"\n").encode("ascii")
rows=[x.split(" ") for x in lines]
row0=rows[0];assert row0[:4]==["V50D_ROW","automatic","flat","off"]
def replace_field(tokens,name,value):
    a=[f"{name}={value}" if t.startswith(name+"=") else t for t in tokens]
    assert a!=tokens;return a
mutations=[text(lines[:-1]),text(lines+[lines[-1]]),text([" ".join(row0+[row0[-1]])]+lines[1:]),
           text([" ".join(row0[:-1])]+lines[1:]),text([" ".join(replace_field(row0,"id","0"))]+lines[1:]),
           text([" ".join(replace_field(row0,"primary","0"))]+lines[1:]),
           text([lines[0].replace("automatic flat off","raw flat off",1)]+lines[1:])]
status=next(x.split("=",1)[1] for x in row0 if x.startswith("status="))
wrong_status="DECODED" if status=="ZSTD_UNAVAILABLE" else "ZSTD_UNAVAILABLE"
mutations.append(text([" ".join(replace_field(row0,"status",wrong_status))]+lines[1:]))
decoded=next(x.split("=",1)[1] for x in row0 if x.startswith("decoded="))
mutations.append(text([" ".join(replace_field(row0,"decoded","0"*64 if decoded!="0"*64 else "1"*64))]+lines[1:]))
whole=rows[4]
mutations.extend([text(lines[:4]+[" ".join(replace_field(whole,"direct_ok","0"))]),
                  text(lines[:4]+[" ".join(replace_field(whole,"writes","1"))]),
                  text(lines[:4]+[" ".join(replace_field(whole,"whole","RESTORED"))])])
for b in mutations:refused(lambda b=b:M.parse_receiver(b,"flat","automatic","off",packets["automatic-flat"],raws,parsed))
ref=plan["receivers"]["raw-flat-on"];good=fixed(P(ref["path"]),ref);gl=good.decode("ascii").splitlines();assert len(gl)==6
refused(lambda:M.parse_receiver(text(gl[:-1]+[gl[-1][:-1]]),"flat","raw","on",packets["raw-flat"],raws,parsed))
refused(lambda:M.parse_receiver(text(gl[:-1]+[gl[-1][:-1]+"g"]),"flat","raw","on",packets["raw-flat"],raws,parsed))
assert read(planpath,1048576)==payload and fixed(observer,plan["observer"])==body
print("LEGACY_CODEC_CROSS_PURE packets=4 receivers=8 decoded=28 unavailable=4 packet_refusals=20 receiver_refusals=14 trailer_integrity=CPP_ONLY native=NO",flush=True)
