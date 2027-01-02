"""Invented fixed hosted PLAN output owner controls, no real I/O."""
import base64
import os
import stat
import unittest
from pathlib import Path
from unittest import mock

import host_plan_source as host


class HostPlanSource(unittest.TestCase):
    def test_exact_runner_output_role_and_invalid_path_before_contact(self):
        temp=Path("/invented/_temp")
        good=temp/"_runner_file_commands"/"set_output_00000000-0000-0000-0000-000000000001"
        self.assertEqual(host.output_path({"GITHUB_OUTPUT":str(good)},temp),good)
        for value in (str(temp/"set_output_00000000-0000-0000-0000-000000000001"),
                      str(good)+".extra", "/elsewhere/"+good.name, str(good.parent)+"/../"+good.name, "x"*4097):
            with mock.patch.object(host,"chain") as chain, mock.patch.object(host.os,"open") as op:
                with self.assertRaises(ValueError):host.birth_output({"GITHUB_OUTPUT":value},temp,())
                chain.assert_not_called();op.assert_not_called()

    def test_output_original_nonempty_wrong_owner_and_link_refuse_before_open(self):
        temp=Path("/invented/_temp");p=temp/"_runner_file_commands"/"set_output_00000000-0000-0000-0000-000000000001"
        empty=(3,7,stat.S_IFREG|0o600,1,host.os.geteuid(),host.os.getegid(),0,1,1)
        for bad in (empty[:6]+(1,)+empty[7:],empty[:3]+(2,)+empty[4:],
                    empty[:4]+(host.os.geteuid()+1,)+empty[5:]):
            with mock.patch.object(host,"chain",return_value=()), mock.patch.object(host,"named",return_value=bad), \
                    mock.patch.object(host.os,"open") as op, mock.patch.object(host.os,"pread") as read:
                with self.assertRaises(ValueError):host.birth_output({"GITHUB_OUTPUT":str(p)},temp,())
                op.assert_not_called();read.assert_not_called()

    def test_output_exact_original_fd_write_eof_close_or_empty_refusal(self):
        temp=Path("/invented/_temp");p=temp/"_runner_file_commands"/"set_output_00000000-0000-0000-0000-000000000001"
        empty=(3,7,stat.S_IFREG|0o600,1,host.os.geteuid(),host.os.getegid(),0,1,1)
        body=b"invented safe wire\n"
        for payload in (body,None):
            final=empty[:6]+(len(body),2,2);state={"written":False,"closed":False}
            def current():return final if state["written"] else empty
            def fst(_):
                if state["closed"]:raise OSError(9,"invented closed")
                return current()
            def write(_,data):state["written"]=True;return len(data)
            def read(_,n,o):return body[o:o+n] if state["written"] else b""
            def close(_):state["closed"]=True
            with mock.patch.object(host,"STICKY",False), mock.patch.object(host,"chain",return_value=()), \
                    mock.patch.object(host,"named",side_effect=lambda *_:current()), \
                    mock.patch.object(host.os,"open",return_value=7) as birth, mock.patch.object(host.os,"fstat",side_effect=fst), \
                    mock.patch.object(host,"mark",side_effect=lambda x:x), mock.patch.object(host.os,"write",side_effect=write) as writer, \
                    mock.patch.object(host.os,"pread",side_effect=read), mock.patch.object(host.os,"fsync") as flush, \
                    mock.patch.object(host.os,"close",side_effect=close) as finish:
                row=host.birth_output({"GITHUB_OUTPUT":str(p)},temp,())
                self.assertEqual(host.retire_output(row,payload),len(body) if payload else 0)
                birth.assert_called_once_with(p,host.os.O_RDWR|host.os.O_NOFOLLOW|host.os.O_NONBLOCK|host.os.O_CLOEXEC)
                finish.assert_called_once_with(7)
                if payload is None:writer.assert_not_called();flush.assert_not_called()
                else:writer.assert_called_once_with(7,body);flush.assert_called_once_with(7)
            self.assertTrue(state["closed"])

    def test_output_roles_canonical_base64_digest_and_no_payload_or_injection(self):
        receipt=b"invented receipt\n";authority=b"invented authority\n"
        outputs={"plan_source_b64":base64.b64encode(receipt).decode(),"plan_source_sha256":host.digest(receipt)}
        body=host.output_body(outputs,authority,host.digest(authority))
        self.assertEqual([x.split(b"=",1)[0]for x in body.splitlines()],
            [b"plan_source_authority_b64",b"plan_source_authority_sha256",b"plan_source_b64",b"plan_source_sha256"])
        for bad in (dict(outputs,extra="payload"),dict(outputs,plan_source_b64="a\nkey=value"),
                    dict(outputs,plan_source_b64=outputs["plan_source_b64"]+"="),
                    dict(outputs,plan_source_sha256="a"*64)):
            with self.assertRaises((ValueError,TypeError)):
                host.output_body(bad,authority,host.digest(authority))
        with self.assertRaises(ValueError):host.output_body(outputs,authority,"0"*64)

    def test_git_head_index_drift_before_child_or_capture(self):
        root=Path("/invented/FlitzFS/FlitzFS");gitrow=object();headrow=object();indexrow=object();wt=object();aux=object();configrow=object()
        for bad in (headrow,indexrow):
            def join(row,*_):
                if row is bad:raise ValueError("invented-original-drift")
            with mock.patch.object(host,"rejoin",side_effect=join), mock.patch.object(host,"STICKY",False), \
                    mock.patch.object(host.os,"memfd_create") as birth, mock.patch.object(host.subprocess,"Popen") as launch, \
                    mock.patch.object(host,"worktree_rejoin") as join_wt, mock.patch.object(host,"git_config_rejoin") as join_cfg:
                with self.assertRaises(ValueError):
                    host.direct_git(["--git-dir="+str(root/".git"),"--work-tree="+str(root),"--literal-pathspecs",
                                     "rev-parse","--verify","HEAD"],root,gitrow,headrow,indexrow,wt,aux,configrow)
                birth.assert_not_called();launch.assert_not_called();join_wt.assert_not_called();join_cfg.assert_not_called()

    def test_git_head_index_original_per_child_pre_post(self):
        root=Path("/invented/FlitzFS/FlitzFS");gitrow=object();headrow=object();indexrow=object();wt=object();aux=object();configrow=object()
        args=["--git-dir="+str(root/".git"),"--work-tree="+str(root),"--literal-pathspecs","rev-parse","--verify","HEAD"]
        for drift_join in (None,2,3,"wt-initial","wt-prelaunch","wt-postterminal","cfg-initial","cfg-prelaunch","cfg-postterminal"):
            events=[];counts={headrow:0,indexrow:0};wt_calls=0;cfg_calls=0
            def join(row,*_):
                if row in counts:
                    counts[row]+=1;events.append("head" if row is headrow else "index")
                    if drift_join is not None and row is indexrow and counts[row]==drift_join:raise ValueError("invented-original-drift")
            def join_worktree(owner):
                nonlocal wt_calls
                self.assertIs(owner,wt);wt_calls+=1;events.append("worktree")
                if drift_join is not None and drift_join=={1:"wt-initial",2:"wt-prelaunch",3:"wt-postterminal"}.get(wt_calls):raise ValueError("invented-worktree-drift")
                return owner
            def join_config(owner,cwd,cap,original,copy):
                nonlocal cfg_calls
                self.assertIs(owner,aux);self.assertEqual(cwd,root);self.assertEqual(cap,16384)
                self.assertIs(original,configrow);self.assertIsNone(copy)
                cfg_calls+=1;events.append("config")
                if drift_join is not None and drift_join=={1:"cfg-initial",2:"cfg-prelaunch",3:"cfg-postterminal"}.get(cfg_calls):
                    raise ValueError("invented-config-drift")
            def launch(*_,**__):
                events.append("launch")
                child=mock.Mock();child.pid=77;child.wait.return_value=0
                return child
            def group(*_):
                events.append("group-absent");raise ProcessLookupError
            def capture(*_):
                events.append("capture");return (b"wanted",b"")
            def meta(fd):return (3,fd,stat.S_IFREG|0o600,0,host.os.geteuid(),host.os.getegid(),0,1,1)
            with mock.patch.object(host,"rejoin",side_effect=join), mock.patch.object(host,"STICKY",False), \
                    mock.patch.object(host.os,"memfd_create",side_effect=[7,8]), mock.patch.object(host.os,"fstat",side_effect=meta), \
                    mock.patch.object(host,"mark",side_effect=lambda x:x), mock.patch.object(host.subprocess,"Popen",side_effect=launch), \
                    mock.patch.object(host.os,"killpg",side_effect=group), mock.patch.object(host,"capture_pair",side_effect=capture), \
                    mock.patch.object(host,"worktree_rejoin",side_effect=join_worktree),mock.patch.object(host,"git_config_rejoin",side_effect=join_config), \
                    mock.patch.object(host,"unknown",side_effect=RuntimeError("invented-sticky")) as unknown:
                if drift_join in ("wt-initial","cfg-initial"):
                    with self.assertRaisesRegex(ValueError,"invented-(worktree|config)-drift"):
                        host.direct_git(args,root,gitrow,headrow,indexrow,wt,aux,configrow)
                    unknown.assert_not_called()
                    expect=["head","index","worktree"]
                    if drift_join=="cfg-initial":expect.append("config")
                    self.assertEqual(events,expect)
                elif drift_join is not None:
                    with self.assertRaisesRegex(RuntimeError,"invented-sticky"):
                        host.direct_git(args,root,gitrow,headrow,indexrow,wt,aux,configrow)
                    unknown.assert_called_once()
                    expect=["head","index","worktree","config","head","index"]
                    if drift_join in ("wt-prelaunch","cfg-prelaunch",3,"wt-postterminal","cfg-postterminal"):expect.append("worktree")
                    if drift_join in ("cfg-prelaunch",3,"wt-postterminal","cfg-postterminal"):expect.append("config")
                    if drift_join in (3,"wt-postterminal","cfg-postterminal"):expect += ["launch","group-absent","head","index"]
                    if drift_join in ("wt-postterminal","cfg-postterminal"):expect.append("worktree")
                    if drift_join=="cfg-postterminal":expect.append("config")
                    self.assertEqual(events,expect)
                else:
                    self.assertEqual(host.direct_git(args,root,gitrow,headrow,indexrow,wt,aux,configrow),b"wanted")
                    unknown.assert_not_called()
                    self.assertEqual(events,["head","index","worktree","config","head","index","worktree","config","launch","group-absent","head","index","worktree","config","capture","head","index","worktree","config"])

    def test_checkout_disabled_worktree_optional_exact_and_drift(self):
        git=Path("/invented/FlitzFS/FlitzFS/.git");p=git/"config.worktree";parents=()
        raw=b"[core]\n\tsparseCheckout = false\n\tsparseCheckoutCone = false\n[index]\n\tsparse = false\n"
        self.assertEqual(host.WORKTREE_DISABLED,raw)
        with mock.patch.object(host,"chain"), mock.patch.object(host,"named",side_effect=FileNotFoundError) as named, \
                mock.patch.object(host,"read_held") as read, mock.patch.object(host,"close") as close:
            own=host.worktree_admission(git,parents)
            self.assertEqual(own,(p,parents,None))
            self.assertEqual(host.worktree_retire(own),{"state":"absent","pin4":None})
            self.assertGreaterEqual(named.call_count,4);read.assert_not_called();close.assert_not_called()
        original=(3,7,stat.S_IFREG|0o400,1,host.os.geteuid(),host.os.getegid(),len(raw),1,1)
        row=[p,parents,original,7,raw]
        with mock.patch.object(host,"chain"),mock.patch.object(host,"named",return_value=original), \
                mock.patch.object(host,"read_held",return_value=row) as read, mock.patch.object(host,"rejoin") as join, mock.patch.object(host,"close") as close:
            own=host.worktree_admission(git,parents);read.assert_called_once_with(p,parents,host.os.geteuid(),len(raw),original)
            self.assertEqual(host.worktree_retire(own),{"state":"disabled-exact","pin4":host.pin(raw)})
            self.assertEqual(join.call_count,2);close.assert_called_once_with(row)
        for bad in (raw.replace(b"false",b"true ",1),raw+b"[include]\npath=x\n",raw.replace(b"index",b"other")):
            wrong=original[:6]+(len(bad),)+original[7:]
            with mock.patch.object(host,"chain"),mock.patch.object(host,"named",return_value=wrong), \
                    mock.patch.object(host,"read_held",return_value=[p,parents,wrong,7,bad]) as read,mock.patch.object(host,"rejoin") as join:
                with self.assertRaises(ValueError):host.worktree_admission(git,parents)
                join.assert_not_called()
                if len(bad)!=len(raw):read.assert_not_called()
        with mock.patch.object(host,"chain"),mock.patch.object(host,"named",return_value=original),mock.patch.object(host,"read_held") as read:
            with self.assertRaises(ValueError):host.worktree_rejoin((p,parents,None))
            read.assert_not_called()
        with mock.patch.object(host,"chain"),mock.patch.object(host,"rejoin",side_effect=ValueError("invented drift")),mock.patch.object(host,"close") as close:
            with self.assertRaises(ValueError):host.worktree_retire((p,parents,row))
            close.assert_not_called()
        for bad in ({"state":"absent","pin4":host.pin(raw)},{"state":"disabled-exact","pin4":host.pin(b"wrong")},{"state":"other","pin4":None}):
            with self.assertRaises(ValueError):host.worktree_summary_valid(bad)

    def test_worktree_exact_summary_binds_source_proof_no_extension(self):
        event={"invented":"identity"};run="123"
        roles={**host.PINS,host.HOST_PATH:host.pin(b"invented host"),host.CONFIG_PATH:host.pin(b"invented config"),host.WORKFLOW_PATH:host.pin(b"invented workflow")}
        args=(event,run,roles,roles[host.HOST_PATH],roles[host.CONFIG_PATH],roles[host.WORKFLOW_PATH],"a"*64)
        absent={"state":"absent","pin4":None}
        disabled={"state":"disabled-exact","pin4":host.pin(host.WORKTREE_DISABLED)}
        self.assertNotEqual(host.source_authority(*args,absent)["sourceProof"],host.source_authority(*args,disabled)["sourceProof"])
        for bad in ({"state":"disabled-exact","pin4":host.pin(b"wrong")},{"state":"other","pin4":None}):
            with self.assertRaises(ValueError):host.source_authority(*args,bad)
        config=(b"core.repositoryformatversion\n0\0core.bare\nfalse\0"
                b"remote.origin.url\nhttps://github.com/strmt7/FlitzFS\0"
                b"remote.origin.fetch\n+refs/heads/*:refs/remotes/origin/*\0")
        host.config_admission(config)
        for value in (b"true",b"false"):
            with self.assertRaises(ValueError):host.config_admission(config+b"extensions.worktreeconfig\n"+value+b"\0")

    def test_git_auxiliary_fixed_absence_original_nested_parent_drift(self):
        git=Path("/invented/FlitzFS/FlitzFS/.git");info=git/"objects"/"info";original=(3,7,stat.S_IFDIR|0o700,1,1,1,0,1,1)
        gp=((git,original),);ip=gp+((git/"objects",original),(info,original))
        aux=(git,gp,ip);paths=[git/"commondir",git/"gitdir",info/"alternates",info/"http-alternates"]
        def joined(path,expected):return ip if path==info else gp
        observed=[]
        def missing(path):observed.append(path);raise FileNotFoundError
        with mock.patch.object(host,"chain",side_effect=joined),mock.patch.object(type(git),"lstat",autospec=True,side_effect=missing):
            self.assertEqual(host.git_auxiliary_admission(git,gp),aux)
            self.assertEqual(observed,paths)
        for bad in paths:
            observed.clear()
            def present(path):
                observed.append(path)
                if path==bad:return object()
                raise FileNotFoundError
            with mock.patch.object(host,"chain",side_effect=joined),mock.patch.object(type(git),"lstat",autospec=True,side_effect=present):
                with self.assertRaises(ValueError):host.git_auxiliary_rejoin(aux)
                self.assertEqual(observed,paths[:paths.index(bad)+1])
        def changed(path,expected):
            if path==info:raise ValueError("invented-nested-parent-drift")
            return gp
        with mock.patch.object(host,"chain",side_effect=changed),mock.patch.object(type(git),"lstat") as named:
            with self.assertRaises(ValueError):host.git_auxiliary_rejoin(aux)
            named.assert_not_called()

    def test_git_config_exact_original_private_copy_before_contact(self):
        root=Path("/invented/FlitzFS/FlitzFS");git=root/".git";base=Path("/invented/flitz-native-plan-source-12")
        gp=((git,(1,)*9),);bp=((base,(2,)*9),);aux=(git,gp,())
        original=[git/"config",gp,(3,)*9,7,b"invented config"]
        copy=[base/"config.ini",bp,(4,)*9,8,original[4]]
        with mock.patch.object(host,"git_auxiliary_rejoin") as join_aux,mock.patch.object(host,"rejoin") as join:
            host.git_config_rejoin(aux,base,128*1024,original,copy)
            join_aux.assert_called_once_with(aux);self.assertEqual(join.call_args_list,[mock.call(original),mock.call(copy)])
            join.reset_mock();join_aux.reset_mock()
            host.git_config_rejoin(aux,root,16384,original,None)
            join_aux.assert_called_once_with(aux);join.assert_called_once_with(original)
        for cwd,cap,row,private in ((base,128*1024,[git/"elsewhere",*original[1:]],copy),
                (base,128*1024,original,[base/"elsewhere",*copy[1:]]),
                (base,128*1024,original,[*copy[:4],b"different"]), (base,128*1024,original,None),
                (root,16384,original,copy), (root,16384,[*original[:1],(),*original[2:]],None)):
            with mock.patch.object(host,"git_auxiliary_rejoin") as join_aux,mock.patch.object(host,"rejoin") as join:
                with self.assertRaises(ValueError):host.git_config_rejoin(aux,cwd,cap,row,private)
                join_aux.assert_not_called();join.assert_not_called()

    def test_git_memfd_original_distinct_inodes_before_launch_or_body(self):
        original=(3,7,stat.S_IFREG|0o600,0,host.os.geteuid(),host.os.getegid(),0,1,1)
        other=original[:1]+(8,)+original[2:]
        host.capture_origins([original,other])
        for rows in ([original,original],[original,(True,)+other[1:]], [original,list(other)]):
            with mock.patch.object(host.os,"fstat") as meta,mock.patch.object(host.os,"pread") as read:
                with self.assertRaises(ValueError):host.capture_pair(7,8,16384,rows)
                meta.assert_not_called();read.assert_not_called()
        with mock.patch.object(host.os,"fstat",return_value=original) as meta, \
                mock.patch.object(host,"mark",side_effect=lambda x:x),mock.patch.object(host.os,"pread") as read:
            with self.assertRaises(ValueError):host.capture_pair(7,8,16384,[original,other])
            self.assertEqual(meta.call_count,2);read.assert_not_called()
        root=Path("/invented/FlitzFS/FlitzFS")
        args=["--git-dir="+str(root/".git"),"--work-tree="+str(root),"--literal-pathspecs","rev-parse","--verify","HEAD"]
        with mock.patch.object(host,"rejoin"),mock.patch.object(host,"worktree_rejoin"),mock.patch.object(host,"git_config_rejoin"), \
                mock.patch.object(host,"STICKY",False),mock.patch.object(host.os,"memfd_create",side_effect=[7,8]), \
                mock.patch.object(host.os,"fstat",return_value=original),mock.patch.object(host,"mark",side_effect=lambda x:x), \
                mock.patch.object(host.subprocess,"Popen") as launch,mock.patch.object(host,"capture_pair") as capture, \
                mock.patch.object(host,"unknown",side_effect=RuntimeError("invented-sticky")) as unknown:
            with self.assertRaisesRegex(RuntimeError,"invented-sticky"):
                host.direct_git(args,root,object(),object(),object(),object(),object(),object())
            unknown.assert_called_once();launch.assert_not_called();capture.assert_not_called()

    def test_fixed_native_tree_and_scoped_source_vector_only(self):
        root=Path("/invented/FlitzFS/FlitzFS")
        prefix=["--git-dir="+str(root/".git"),"--work-tree="+str(root),"--literal-pathspecs"]
        roles=sorted(set(host.PINS)|{host.HOST_PATH,host.CONFIG_PATH,host.WORKFLOW_PATH})
        for args in (["rev-parse","--verify","HEAD^{tree}"],["ls-tree","-r","-z","--full-tree","HEAD","--",*roles],
                     ["ls-files","--stage","-z","--",*roles]):
            host.admit_git_args(prefix+args,root,16384)
        for args in (["rev-parse","--verify","HEAD^"],["ls-tree","--full-tree","HEAD","--"],
                     ["ls-tree","-r","-z","--full-tree","HEAD","--",*roles[:-1]]):
            with self.assertRaises(ValueError):host.admit_git_args(prefix+args,root,16384)


if __name__=="__main__":
    unittest.main()
