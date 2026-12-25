"""Pure authored push event/commit/complete changed-role boundary controls."""
import copy
import hashlib
import json
from pathlib import Path
import sys
import types

PIN=(11567,"9e95c0e13ca5cef86cc8c9e6a2bbb98290c2b7601767a03c746e030596570ff4")

def need(ok):
    if not ok:
        raise AssertionError("fixed synthetic push gate test")

def main():
    need(len(sys.argv)==2 and sys.flags.isolated and sys.flags.dont_write_bytecode and sys.flags.no_site)
    file=Path(sys.argv[1])
    raw=file.read_bytes()
    need((len(raw),hashlib.sha256(raw).hexdigest())==PIN)
    mod=types.ModuleType("exact_public_push_gate")
    exec(compile(raw,str(file),"exec",dont_inherit=True,optimize=0),mod.__dict__)
    tree="1"*40
    newtree="2"*40
    previous=("tree "+tree+"\nauthor Fixture <fixture@example.invalid> 1 +0000\n"
              "committer Fixture <fixture@example.invalid> 1 +0000\n\nOld synthetic.\n").encode("ascii")
    before=mod.native_commit(previous)
    def commit(parents):
        return ("tree "+newtree+"\n"+"".join("parent "+v+"\n" for v in parents)+
                "author Fixture <fixture@example.invalid> 2 +0000\n"
                "committer Fixture <fixture@example.invalid> 2 +0000\n\nNew synthetic.\n").encode("ascii")
    current=commit([before])
    head=mod.native_commit(current)
    paths=mod.APPROVED_PATHS
    diff=b"".join(p.encode("ascii")+b"\0" for p in paths)
    event={"repository":{"full_name":mod.REPO,"private":False,"visibility":"public"},
           "ref":mod.BRANCH,"before":before,"after":head,
           "created":False,"deleted":False,"forced":False,
           "commits":[{"id":head,"distinct":True}],"head_commit":{"id":head,"distinct":True}}
    parsed=mod.strict_event(json.dumps(event).encode())
    need(mod.event_claim(parsed,head,before)=={"head":head,"before":before,"commits":1})
    want={"head":head,"before":before,"tree":newtree,"before_tree":tree,"changed":len(paths)}
    need(mod.commit_join(current,previous,head,before,tree,diff,paths)==want)
    # The same exact roster may be ordered differently by native Git.
    need(mod.commit_join(current,previous,head,before,tree,b"".join(p.encode()+b"\0" for p in reversed(paths)),paths)==want)
    observed=0
    def refuse(label,fn):
        nonlocal observed
        try:
            fn()
        except mod.PushHold as e:
            need(e.reason==label)
            observed+=1
        else:
            need(False)
    for raw,reason in (
        (b"{}",None),(b'{"before":"x","before":"y"}',"event-json"),(b'{"x":NaN}',"event-json"),
        (b"\xff","event-json"),(b"[]","event-json"),(b"","event-extent"),
        (b"x"*(mod.CAP+1),"event-extent"),
    ):
        if reason is None:need(mod.strict_event(raw)=={})
        else:refuse(reason,lambda raw=raw:mod.strict_event(raw))
    changes=(
        ("repository",{"full_name":"another/repo","private":False,"visibility":"public"},"event-context"),
        ("repository",{"full_name":mod.REPO,"private":True,"visibility":"private"},"event-context"),
        ("repository",{"full_name":mod.REPO,"private":False,"visibility":"internal"},"event-context"),
        ("ref","refs/heads/another","event-context"),("before","3"*40,"event-before-head"),
        ("after","3"*40,"event-before-head"),("created",True,"event-flags"),("deleted",True,"event-flags"),
        ("forced",True,"event-flags"),("forced",0,"event-flags"),("commits",[],"event-singleton"),
        ("commits",[{"id":head,"distinct":True},{"id":head,"distinct":True}],"event-singleton"),
        ("commits",[{"id":head,"distinct":False}],"event-singleton"),
        ("head_commit",{"id":"3"*40,"distinct":True},"event-singleton"),
        ("head_commit",None,"event-singleton"),
    )
    for name,value,reason in changes:
        x=copy.deepcopy(event)
        x[name]=value
        refuse(reason,lambda x=x:mod.event_claim(x,head,before))
    def joined(cur=current,prev=previous,h=head,b=before,t=tree,d=diff,p=paths):
        return mod.commit_join(cur,prev,h,b,t,d,p)
    refuse("commit-identity",lambda:joined(cur=current+b"x"))
    refuse("commit-identity",lambda:joined(prev=previous+b"x"))
    refuse("commit-before-tree",lambda:joined(t="3"*40))
    merge=commit([before,"3"*40])
    refuse("commit-parent",lambda:joined(cur=merge,h=mod.native_commit(merge)))
    other=commit(["3"*40])
    refuse("commit-parent",lambda:joined(cur=other,h=mod.native_commit(other)))
    invalid=current.replace(b"\n\n",b"\n",1)
    refuse("commit-header",lambda:joined(cur=invalid,h=mod.native_commit(invalid)))
    refuse("changed-format",lambda:joined(d=diff[:-1]))
    refuse("changed-format",lambda:joined(d=diff+paths[0].encode()+b"\0"))
    refuse("changed-format",lambda:joined(d=diff+b"\0"))
    refuse("changed-exact",lambda:joined(d=diff+b"other.py\0"))
    refuse("changed-exact",lambda:joined(d=diff[len(paths[0])+1:]))
    refuse("changed-exact",lambda:joined(d=diff.replace(paths[0].encode(),b"../outside",1)))
    refuse("changed-roster",lambda:joined(p=tuple(reversed(paths))))
    refuse("changed-roster",lambda:joined(p=paths+(paths[-1],)))
    refuse("changed-roster",lambda:joined(p=paths+("x/../y",)))
    need(observed==36)
    print("CLANG_PUBLIC_PUSH_GATE_SYNTHETIC positives=4 refusals="+str(observed)+" git=NO workflow=NO scanner=NO")

if __name__=="__main__":
    main()
