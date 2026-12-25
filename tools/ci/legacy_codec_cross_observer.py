"""Independent bounded test-only observer for the authored V50d cross-codec fixture.
No product serializer, codec, cryptographic implementation, or live provider.
All actual selected data/frame and BLAKE3 validation remains in the linked C++ fixture.
"""
import hashlib
import struct
import sys

if sys.flags.optimize:
    raise RuntimeError("cross-transfer observer requires active assertions")

def mb(b):
    return {"bytes":len(b),"sha256":hashlib.sha256(b).hexdigest(),
            "git":hashlib.sha1(b"blob "+str(len(b)).encode()+b"\0"+b, usedforsecurity=False).hexdigest()}
def parse_fields(tokens,expected):
    vals={}
    for token in tokens:
        key,sep,value=token.partition("=")
        assert sep=="=" and key not in vals and value
        vals[key]=value
    assert list(vals)==list(expected)
    return vals
def decnum(value):
    assert value.isascii() and value.isdecimal() and len(value)<=20
    n=int(value)
    assert 0<=n<2**64 and str(n)==value
    return n
def digest(value):
    assert len(value)==64 and all(c in "0123456789abcdef" for c in value)
    return value
stage_fields=("format","wire","seq","floor_seq","floor_checkpoint","gen","checkpoint","next","rows","extents","charged",
    "records","logical","stored_one","stored_all","physical","image","head","gross","c0","c1","c2","c3","segments",
    "metadata","writes","flushes","write_bytes","head_writes","head_flushes","head_write_bytes","cold_reads",
    "cold_read_bytes","cold_head_reads","cold_head_read_bytes")
block_fields=("block","id","gen","logical","stored","codec","decoded","encoded")
def parse(raw,mode):
    assert mode in ("raw","automatic") and isinstance(raw,bytes) and 0<len(raw)<=1048576
    assert raw.endswith(b"\n") and b"\r" not in raw
    lines=raw.decode("ascii").splitlines();assert len(lines)==22
    out_rows={};at=0
    for kind in ("flat","paged"):
        for step in ("old","compact"):
            tokens=lines[at].split(" ");at+=1
            assert tokens[:4]==["CODEC_STAGE",mode,kind,step]
            fields=parse_fields(tokens[4:],stage_fields)
            vals={k:decnum(v) for k,v in fields.items()}
            assert vals["rows"]==4 and vals["extents"]==4 and vals["charged"]==5 and vals["next"]==6
            assert 0<vals["floor_seq"]<=vals["seq"] and 0<vals["floor_checkpoint"]<=vals["checkpoint"]
            assert vals["gen"]==vals["checkpoint"]+1
            if step=="old":assert vals["floor_seq"]<vals["seq"]
            else:assert vals["floor_seq"]==vals["seq"] and vals["floor_checkpoint"]==vals["checkpoint"]
            assert vals["head"]==131072 and vals["gross"]==vals["head"]+vals["image"] and 0<vals["physical"]<=vals["image"]<=32*1024*1024
            assert all(vals[k]>0 for k in ("writes","flushes","write_bytes","head_writes","head_flushes","head_write_bytes",
                "cold_reads","cold_read_bytes","cold_head_reads","cold_head_read_bytes"))
            assert vals["records"]==sum(vals["c"+str(i)] for i in range(4))
            assert 4*65536<vals["logical"] and vals["stored_one"]<=vals["logical"]
            if kind=="flat":
                assert vals["records"]==5 and vals["wire"]==vals["format"] and vals["format"] in (5,6,7)
                assert vals["stored_all"]==vals["stored_one"] and vals["segments"]==5 and vals["metadata"]==0
            else:
                assert vals["records"]==11 and vals["wire"]==3 and vals["format"]==7
                assert vals["stored_all"]==2*vals["stored_one"] and vals["metadata"]>0
                assert vals["segments"]>=2*(vals["records"]+vals["metadata"])
            if mode=="raw":
                assert vals["stored_one"]==vals["logical"] and vals["c0"]==vals["records"]
            blocks={}
            for ordinal in (0,1,2,4):
                tokens=lines[at].split(" ");at+=1
                assert tokens[:4]==["CODEC_BLOCK",mode,kind,step]
                d=parse_fields(tokens[4:],block_fields);block={k:(digest(v) if k in ("decoded","encoded") else decnum(v)) for k,v in d.items()}
                assert block["block"]==ordinal and block["id"]>1 and 0<block["gen"]<=vals["gen"] and block["logical"]==65536
                assert 0<=block["codec"]<=3 and block["stored"]<=block["logical"]
                if block["codec"]==0:
                    assert block["stored"]==block["logical"] and block["decoded"]==block["encoded"]
                else: assert 0<block["stored"]<block["logical"] # actual nonzero authored extents
                if mode=="raw":assert block["codec"]==0
                if mode=="automatic" and ordinal==0:assert block["codec"]==1
                if mode=="automatic" and ordinal==2:assert block["codec"]==3 and block["stored"]==1
                blocks[ordinal]=block
            assert len({x["id"] for x in blocks.values()})==4
            assert sum(x["stored"] for x in blocks.values())<=vals["stored_one"]
            out_rows[(kind,step)]={"stage":vals,"blocks":blocks}
        a,b=out_rows[(kind,"old")],out_rows[(kind,"compact")]
        assert a["blocks"]==b["blocks"]
        assert b["stage"]["checkpoint"]==a["stage"]["gen"]+1 and b["stage"]["gen"]==a["stage"]["gen"]+2
        for key in ("format","wire","seq","next","rows","extents","charged","records","logical"):
            assert a["stage"][key]==b["stage"][key]
    assert at==20
    tokens=lines[at].split(" ");at+=1
    assert len(tokens)==3 and tokens[:2]==["CODEC_PAYLOAD",mode]
    hx=tokens[2];assert len(hx)==524334 and all(c in "0123456789abcdef" for c in hx)
    payload=bytes.fromhex(hx)
    assert len(payload)==262167 and hashlib.sha256(payload).hexdigest()=="7bc653aedff827f61a69a1b821d5772586b28f31e033bb8130fd2b6423e69952"
    assert payload[3*65536:4*65536]==bytes(65536)
    assert payload[2*65536:3*65536]==bytes([0xa7])*65536
    assert [out_rows[("flat","old")]["blocks"][i]["decoded"] for i in (0,1,2,4)]==[
        out_rows[("paged","old")]["blocks"][i]["decoded"] for i in (0,1,2,4)]
    assert lines[at]=="CODEC_CONTINUITY "+mode+" cells=2 stages=4 panel_blocks=16 panel_bytes=262167 retired_allocator=2 original_unchanged=2"
    return {"mode":mode,"body":mb(payload),"rows":[{"storage":k[0],"phase":k[1],**v} for k,v in out_rows.items()]}
conversion_stage_fields=("target","selector","format","legacy_wire","seq","floor_seq","floor_checkpoint","gen",
    "checkpoint","next","rows","extents","charged","frames","shapes","records","logical","stored_one","stored_all",
    "physical","image","head","gross","c0","c1","c2","c3","segments","metadata","writes","flushes","write_bytes",
    "head_writes","head_flushes","head_write_bytes","cold_reads","cold_read_bytes","cold_head_reads","cold_head_read_bytes")
conversion_block_fields=block_fields+("frame",)
def conversion_parse(raw,mode):
    assert mode in ("raw","automatic") and isinstance(raw,bytes) and 0<len(raw)<=1048576
    assert raw.endswith(b"\n") and b"\r" not in raw
    lines=raw.decode("ascii").splitlines();assert len(lines)==34
    rows_={};backfills={};at=0
    for origin in ("flat","paged"):
        for phase in ("old","imported","final"):
            tokens=lines[at].split(" ");at+=1
            assert tokens[:4]==["CONVERT_STAGE",mode,origin,phase]
            fields=parse_fields(tokens[4:],conversion_stage_fields)
            vals={k:(v if k in ("target","selector") else decnum(v)) for k,v in fields.items()}
            assert vals["target"]==(origin if phase=="old" else "indexed")
            assert vals["selector"]==("absent" if phase=="imported" else "bound")
            assert vals["format"]==((5 if origin=="flat" else 7) if phase=="old" else 2)
            assert vals["legacy_wire"]==((5 if origin=="flat" else 3) if phase=="old" else 0)
            assert vals["rows"]==4 and vals["extents"]==4 and vals["charged"]==5 and vals["next"]==6
            assert vals["frames"]==(262144 if phase=="old" else 196727)
            assert vals["shapes"]==(2 if phase=="final" else 0)
            assert vals["gen"]==vals["checkpoint"]+1 and vals["checkpoint"]>0
            assert vals["gross"]==vals["head"]+vals["image"] and 0<vals["physical"]<=vals["image"]<=32*1024*1024
            assert all(vals[k]>0 for k in ("writes","flushes","write_bytes","cold_reads","cold_read_bytes"))
            head_fields=("head_writes","head_flushes","head_write_bytes","cold_head_reads","cold_head_read_bytes")
            if phase=="imported":
                assert vals["head"]==0 and vals["floor_seq"]==vals["floor_checkpoint"]==0
                assert all(vals[k]==0 for k in head_fields)
            else:
                assert vals["head"]==131072 and all(vals[k]>0 for k in head_fields)
                if phase=="old":assert 0<vals["floor_seq"]<vals["seq"] and 0<vals["floor_checkpoint"]<=vals["checkpoint"]
                else:assert vals["floor_seq"]==vals["seq"] and vals["floor_checkpoint"]==vals["checkpoint"]
            assert vals["records"]==sum(vals["c"+str(i)] for i in range(4))
            assert vals["logical"]>vals["frames"] and 0<vals["stored_one"]<=vals["logical"]
            if phase=="old" and origin=="flat":
                assert vals["records"]==5 and vals["stored_all"]==vals["stored_one"] and vals["segments"]==5 and vals["metadata"]==0
            else:
                assert vals["stored_all"]==2*vals["stored_one"] and vals["metadata"]>0
                assert vals["segments"]>=2*(vals["records"]+vals["metadata"])
                if phase=="old":assert vals["records"]==11
            if mode=="raw":assert vals["stored_one"]==vals["logical"] and vals["c0"]==vals["records"]
            blocks={}
            for ordinal in (0,1,2,4):
                tokens=lines[at].split(" ");at+=1
                assert tokens[:4]==["CONVERT_BLOCK",mode,origin,phase]
                f=parse_fields(tokens[4:],conversion_block_fields)
                b={k:(digest(v) if k in ("decoded","encoded","frame") else decnum(v)) for k,v in f.items()}
                assert b["block"]==ordinal and b["id"]>1 and 0<b["gen"]<=vals["gen"]
                assert b["logical"]==(65536 if phase=="old" else (47 if ordinal==4 else 65560))
                assert 0<=b["codec"]<=3 and b["stored"]<=b["logical"]
                if b["codec"]==0:assert b["stored"]==b["logical"] and b["decoded"]==b["encoded"]
                else:assert 0<b["stored"]<b["logical"]  # these four records are not all-zero
                if mode=="raw":assert b["codec"]==0
                if mode=="automatic" and phase=="old" and ordinal==0:assert b["codec"]==1
                if mode=="automatic" and phase=="old" and ordinal==2:assert b["codec"]==3 and b["stored"]==1
                blocks[ordinal]=b
            assert len({x["id"] for x in blocks.values()})==4
            assert sum(x["logical"] for x in blocks.values())==vals["frames"]
            assert sum(x["stored"] for x in blocks.values())<=vals["stored_one"]
            rows_[(origin,phase)]={"stage":vals,"blocks":blocks}
        a=rows_[(origin,"old")]["stage"];b=rows_[(origin,"imported")];c=rows_[(origin,"final")]
        assert a["seq"]==b["stage"]["seq"] and c["stage"]["seq"]==b["stage"]["seq"]+2
        assert c["stage"]["gen"]==b["stage"]["gen"]+4 and c["stage"]["checkpoint"]==b["stage"]["checkpoint"]+4
        assert b["blocks"]==c["blocks"]   # full same-target frame digest and object identity/generation
        tokens=lines[at].split(" ");at+=1
        assert tokens[:3]==["CONVERT_BACKFILL",mode,origin]
        f=parse_fields(tokens[3:],("scan","publish","resume","extents","frame_bytes","next_extent",
                "already_indexed_refused","allocator","source_unchanged","imported_unchanged"))
        assert decnum(f["scan"])>0 and f["resume"]=="1/1" and f["publish"]=="2" and f["extents"]=="4"
        assert f["frame_bytes"]=="196727" and f["next_extent"]=="5"
        assert all(f[k]=="1" for k in ("already_indexed_refused","allocator","source_unchanged","imported_unchanged"))
        backfills[origin]=f
    assert at==32
    tokens=lines[at].split(" ");at+=1
    assert len(tokens)==3 and tokens[:2]==["CONVERT_PAYLOAD",mode]
    hx=tokens[2];assert len(hx)==524334 and all(c in "0123456789abcdef" for c in hx)
    payload=bytes.fromhex(hx)
    assert len(payload)==262167 and hashlib.sha256(payload).hexdigest()=="7bc653aedff827f61a69a1b821d5772586b28f31e033bb8130fd2b6423e69952"
    assert payload[3*65536:4*65536]==bytes(65536) and payload[2*65536:3*65536]==bytes([0xa7])*65536
    for phase in ("old","imported","final"):
        # Different physical stores and identities are not frame-equal; only
        # exact logical block bodies must agree for each origin of a phase.
        assert [x["decoded"] for x in rows_[("flat",phase)]["blocks"].values()]==[
                x["decoded"] for x in rows_[("paged",phase)]["blocks"].values()]
    assert lines[at]=="CONVERT_CONTINUITY "+mode+" cells=2 stages=6 blocks=24 panel_bytes=262167 backfills=4 allocator=2 immutable_sources=2 immutable_imports=2"
    return {"mode":mode,"body":mb(payload),"rows":[{"origin":k[0],"phase":k[1],**v} for k,v in rows_.items()],"backfills":backfills}

packet_cap=5*1024*1024
def selected_old(conversions,origin,policy):
    assert origin in ("flat","paged") and policy in ("raw","automatic")
    arm="convert-automatic-on" if policy=="automatic" else "convert-raw-on"
    matched=[v for v in conversions[arm]["rows"] if v["origin"]==origin and v["phase"]=="old"]
    assert len(matched)==1
    return matched[0]
def checked_packet(raw,origin,policy,conversions,parsed):
    assert origin in ("flat","paged") and policy in ("raw","automatic") and isinstance(raw,bytes)
    assert raw.endswith(b"\n") and b"\r" not in raw and 320<len(raw)<=2*packet_cap+1
    hx=raw[:-1];assert len(hx)%2==0 and all(c in b"0123456789abcdef" for c in hx)
    packet=bytes.fromhex(hx.decode("ascii"));assert packet[:8]==b"FLTZDPR1"
    assert struct.unpack_from("<4I",packet,8)==(1,int(origin=="paged"),int(policy=="automatic"),4)
    gen,cp,seq,fseq,fcp,image_bytes,head_bytes,capacity,reserved=struct.unpack_from("<9Q",packet,56)
    old=selected_old(conversions,origin,policy);a=old["stage"]
    assert (gen,cp,seq,fseq,fcp,image_bytes,head_bytes)==tuple(a[k] for k in ("gen","checkpoint","seq","floor_seq","floor_checkpoint","image","head"))
    assert capacity==(128*1024*1024 if origin=="paged" else 0) and reserved==0
    assert head_bytes==131072 and image_bytes<=4*1024*1024 and len(packet)<=packet_cap
    tag=(180 if policy=="automatic" else 160)+(4 if origin=="paged" else 0)
    assert packet[24:40]==bytes([43,tag])+bytes(14) and packet[40:56]==bytes([43,tag+1])+bytes(14)
    at=128;head=packet[at:at+head_bytes];at+=head_bytes;image=packet[at:at+image_bytes];at+=image_bytes
    assert len(head)==head_bytes and len(image)==image_bytes
    rows_=[];all_ranges=[]
    for number in (0,1,2,4):
        assert at+64<=len(packet)-32
        block,key,generation,logical,stored,codec,nprimary,npeer,frame_bytes,z0,z1=struct.unpack_from("<3Q6I2Q",packet,at);at+=64
        b=old["blocks"][number]
        # Prior same-format actor used exactly this source identity; conversion
        # uses different identities. Compare only the data-domain metadata/digests,
        # NOT conversion frame digest (frame includes image identity).
        old_label="automatic-on" if policy=="automatic" else "raw-on"
        previous=[v for v in parsed[old_label]["rows"] if v["storage"]==origin and v["phase"]=="old"]
        assert len(previous)==1 and {k:v for k,v in b.items() if k!="frame"}==previous[0]["blocks"][number]
        assert (block,key,generation,logical,stored,codec)==tuple(b[k] for k in ("block","id","gen","logical","stored","codec"))
        assert frame_bytes==128+stored and 1<=nprimary<=32 and 0<=npeer<=32 and z0==z1==0
        assert (nprimary==1 and npeer==0) if origin=="flat" else npeer>0
        ranges=[]
        for n in (nprimary,npeer):
            ran=[];total=0
            for _ in range(n):
                assert at+16<=len(packet)-32
                off,size=struct.unpack_from("<2Q",packet,at);at+=16
                assert size>0 and off+size<=image_bytes
                total+=size;assert total<=frame_bytes
                ran.append((off,size));all_ranges.append((off,off+size))
            assert total==(frame_bytes if n else 0)
            ranges.append(ran)
        assert at+frame_bytes<=len(packet)-32
        frame=packet[at:at+frame_bytes];at+=frame_bytes
        for ran in ranges:
            if ran:assert b"".join(image[off:off+size] for off,size in ran)==frame
        assert frame[:8]==b"FLTXDAT1" and struct.unpack_from("<2I2Q2I",frame,8)==(1,codec,key,generation,logical,stored)
        assert frame[40:56]==packet[40:56]
        if codec==0:assert not any(frame[56:96])
        else:assert frame[56:88].hex()==b["decoded"] and not any(frame[88:96])
        if codec==1:assert frame[128:132]==bytes.fromhex("28b52ffd")
        rows_.append({"block":block,"id":key,"gen":generation,"logical":logical,"stored":stored,"codec":codec,
                      "primary":ranges[0],"peer":ranges[1],"frame":mb(frame),
                      "stored_body":mb(frame[128:]),"prior_blake3":{k:b[k] for k in ("encoded","decoded")}})
    assert at+32==len(packet)
    all_ranges.sort();assert all(x[1]<=y[0] for x,y in zip(all_ranges,all_ranges[1:]))
    return {"core":mb(packet),"head":mb(head),"image":mb(image),"volume":packet[24:40].hex(),
            "image_id":packet[40:56].hex(),"rows":rows_,"packet_digest_claimed":packet[-32:].hex(),
            "geometry":a}

transfer_row_fields=("block","id","gen","logical","stored","codec","primary","peer","payload","frame","decoded","status")
transfer_whole_fields=("packet","image","head","gen","checkpoint","floor_seq","floor_checkpoint","resolves",
                       "direct_ok","direct_refused","whole","panel_bytes","image_reads","head_reads","writes","flushes")
def parse_receiver(raw,origin,policy,arm,packet,raws,parsed):
    assert origin in ("flat","paged") and policy in ("raw","automatic") and arm in ("on","off")
    assert isinstance(raw,bytes) and 0<len(raw)<=1048576
    assert raw.endswith(b"\n") and b"\r" not in raw
    lines=raw.decode("ascii").splitlines();failed=policy=="automatic" and arm=="off"
    assert len(lines)==(5 if failed else 6)
    result=[]
    for n,line in enumerate(lines[:4]):
        tokens=line.split(" ");assert tokens[:4]==["V50D_ROW",policy,origin,arm]
        f=parse_fields(tokens[4:],transfer_row_fields)
        r=packet["rows"][n]
        for k in ("block","id","gen","logical","stored","codec"):
            assert decnum(f[k])==r[k]
        assert decnum(f["primary"])==len(r["primary"]) and decnum(f["peer"])==len(r["peer"])
        assert digest(f["payload"])==r["prior_blake3"]["encoded"]
        digest(f["frame"])
        refused=failed and r["codec"]==1
        assert f["status"]==("ZSTD_UNAVAILABLE" if refused else "DECODED")
        if refused:assert f["decoded"]=="UNAVAILABLE"
        else:assert digest(f["decoded"])==r["prior_blake3"]["decoded"]
        result.append(f)
    tokens=lines[4].split(" ");assert tokens[:4]==["V50D_WHOLE",policy,origin,arm]
    whole=parse_fields(tokens[4:],transfer_whole_fields);a=packet["geometry"]
    digest(whole["packet"]) # actual C++ BLAKE3 of complete wire including trailer
    for k in ("image","head","gen","checkpoint","floor_seq","floor_checkpoint"):
        assert decnum(whole[k])==a[k]
    assert all(decnum(whole[k])==0 for k in ("writes","flushes"))
    assert decnum(whole["resolves"])==1 and decnum(whole["image_reads"])>0 and decnum(whole["head_reads"])>0
    assert (decnum(whole["direct_ok"]),decnum(whole["direct_refused"]))==((2,2) if failed else (4,0))
    assert decnum(whole["panel_bytes"])==(0 if failed else 262167)
    if failed:
        assert whole["whole"] in ("BACKING_OBJECT_STORAGE_FAILURE","HEAD_IMAGE_STORAGE_FAILURE")
        payload=None
    else:
        assert whole["whole"]=="RESTORED"
        tokens=lines[5].split(" ");assert len(tokens)==5 and tokens[:4]==["V50D_PANEL",policy,origin,arm]
        hx=tokens[4];assert len(hx)==524334 and all(c in "0123456789abcdef" for c in hx)
        # Compare actual full cold bytes to true old mode output, not expected substitution.
        old_mode="automatic-on" if policy=="automatic" else "raw-on"
        previous=[x.split(" ")[2] for x in raws[old_mode].decode("ascii").splitlines() if x.startswith("CODEC_PAYLOAD ")]
        assert previous==[hx]
        payload=mb(bytes.fromhex(hx));assert payload==parsed[old_mode]["body"]
    return {"selected_rows":result,"whole":whole,"cold_panel":payload}

