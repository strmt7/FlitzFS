#!/usr/bin/env python3
"""Check fault coverage, report rejection and owned fixture retention."""
import copy
import hashlib
import json
import os
import stat
from types import SimpleNamespace
from pathlib import Path
import sys
import subprocess
import tempfile
import unittest
from unittest.mock import patch
import probe_store_interruptions as campaign
from probe_store_interruptions import (merge_reports,validate_partitions,BASIC_PHASES,BASIC_SCOPE,
    campaign_limits,validate_basic_report,DENSE_PHASES,DENSE_SCOPE,LEGACY_PHASES,LEGACY_SCOPE)

def reports():
    coverage=[dict(policy="raw",phase="mutation",
                   events=[dict(op=op) for op in ("write-before","write-after","flush-before","flush-after")],
                   completed=dict(recovered=2,continued=3))]
    output=[]
    for partition in range(2):
        output.append(dict(schema=2,commit="a"*40,platform="nt",complete=True,
            partition=partition,partitions=2,planned_cases=4,cases=2,coverage=copy.deepcopy(coverage),
            scope="test",limits=dict(partition_seconds=180,process_seconds=15),elapsed_seconds=1,
            results=[dict(ordinal=i,policy="raw",phase="mutation",cut=i+1,
                          operation=coverage[0]["events"][i]["op"],forced_exit=1,
                          acknowledged=1,recovered=2,continued=3) for i in range(partition,4,2)]))
    return output

class CampaignReports(unittest.TestCase):
    def test_exact_union_and_order(self):
        merged=merge_reports(list(reversed(reports())))
        self.assertEqual(merged["cases"],4)
        self.assertEqual([r["ordinal"] for r in merged["results"]],list(range(4)))
        self.assertIsNone(merged["partition"])
        self.assertTrue(merged["complete"])
        self.assertNotIn("probe_binding",merged)

    def test_merge_requires_matching_probe_bindings_when_present(self):
        binding=dict(checkout_tree="c"*40,executable=dict(bytes=19,sha256="d"*64))
        data=reports()
        for report in data:
            report["probe_binding"]=copy.deepcopy(binding)
        self.assertEqual(merge_reports(data)["probe_binding"],binding)
        for field,value in (("bytes",20),("sha256","e"*64)):
            other=copy.deepcopy(data)
            other[1]["probe_binding"]["executable"][field]=value
            with self.subTest(field=field),self.assertRaisesRegex(RuntimeError,"partition identities"):
                merge_reports(other)
        data[1]["probe_binding"]["checkout_tree"]="e"*40
        with self.assertRaisesRegex(RuntimeError,"partition identities"):
            merge_reports(data)
        del data[1]["probe_binding"]
        with self.assertRaisesRegex(RuntimeError,"partition identities"):
            merge_reports(data)

    def test_merge_refuses_malformed_matching_probe_bindings(self):
        for field,value in (("bytes",True),("bytes",0),("sha256","D"*64)):
            data=reports()
            for report in data:
                binding=dict(checkout_tree="c"*40,executable=dict(bytes=19,sha256="d"*64))
                binding["executable"][field]=value
                report["probe_binding"]=binding
            with self.subTest(field=field,value=value),self.assertRaisesRegex(RuntimeError,"invalid interruption probe binding"):
                merge_reports(data)

    def test_lost_duplicate_relabelled_or_unsafe_case_rejected(self):
        def reject(mutation):
            data=reports();mutation(data)
            with self.assertRaises(RuntimeError):
                merge_reports(data)
        reject(lambda r:r.pop())
        reject(lambda r:r[1].update(partition=0))
        reject(lambda r:r[1]["results"].pop())
        reject(lambda r:r[1]["results"][0].update(ordinal=0))
        reject(lambda r:r[1]["results"][0].update(cut=4))
        reject(lambda r:r[1]["results"][0].update(operation="ack"))
        reject(lambda r:r[1]["results"][0].update(forced_exit=0))
        reject(lambda r:r[1]["results"][0].update(recovered=0))
        reject(lambda r:r[1]["results"][0].update(continued=2))
        reject(lambda r:r[1].update(complete=False))
        reject(lambda r:r[1].update(commit="b"*40))
        reject(lambda r:r[1].update(platform="posix"))
        reject(lambda r:r[1].update(planned_cases=5))
        reject(lambda r:r[1]["limits"].update(process_seconds=99))
        reject(lambda r:r[1]["coverage"][0]["events"][0].update(op="wrong"))
        reject(lambda r:[x.update(planned_cases=1025) for x in r])

    def test_partition_bounds(self):
        for partition,parts in ((0,1),(0,2),(1,2),(0,4),(1,4),(2,4),(3,4)):
            validate_partitions(partition,parts)
        for partition,parts in ((-1,2),(2,2),(0,0),(0,3),(1,1),(4,4),(False,4),(0,True)):
            with self.assertRaises(RuntimeError):
                validate_partitions(partition,parts)


def fake_completed_roles(retirements):
    # This helper is used only with execute itself patched out. No process
    # is launched; a fully-retired direct-role shape is the test fixture.
    for pid,role in enumerate(("writer","recover"),100):
        retirements[role].update(state="retired",pid=pid,returncode=0,
            reader_started=True,reader_retired=True)

class FixtureRetention(unittest.TestCase):
    def probe(self,root):
        folder=root/"Release" if campaign.os.name=="nt" else root
        if folder!=root:
            folder.mkdir()
            self.addCleanup(folder.rmdir)
        path=folder/("flitzfs_store_crash_probe.exe" if campaign.os.name=="nt" else "flitzfs_store_crash_probe")
        with path.open("xb") as output:
            output.write(b"selected probe")
        self.addCleanup(path.unlink)
        return path

    def write_fixture(self,fixture,data):
        def cleanup():
            if fixture.exists():
                for name in (".owner","unrelated.bin","image.fltx"):
                    (fixture/name).unlink(missing_ok=True)
                fixture.rmdir()

        self.addCleanup(cleanup)
        with (fixture/"image.fltx").open("xb") as output:
            output.write(data)

    def test_failed_campaign_reports_the_preserved_image(self):
        root=Path(tempfile.mkdtemp(prefix="flitzfs-retention-test-"))
        self.addCleanup(root.rmdir)
        probe=self.probe(root)
        report=root/"result.json"
        self.addCleanup(report.unlink,missing_ok=True)
        exported=report.with_suffix(".fixture")

        def cleanup_export():
            if exported.is_dir():
                for name in ("image.fltx","unrelated.bin"):
                    (exported/name).unlink(missing_ok=True)
                exported.rmdir()

        self.addCleanup(cleanup_export)

        def time_out(binary,fixture,token,policy,phase,cut,states,*,retirements):
            self.write_fixture(fixture,b"interrupted data")
            raise TimeoutError("fixture deadline")

        with patch.object(campaign,"execute",side_effect=time_out), \
             patch.object(sys,"argv",[sys.argv[0],"--capture-failed-fixture","--build",str(root),"--output",str(report)]), \
             patch("builtins.print"),self.assertRaises(TimeoutError):
            campaign.main()
        result=json.loads(report.read_bytes())
        self.assertFalse(result["complete"])
        self.assertEqual(result["probe_binding"]["executable"],campaign.binary_identity(probe))
        self.assertEqual(result["error"],"TimeoutError: fixture deadline")
        fixture=Path(result["active_case"]["retained_fixture_directory"])
        self.assertEqual((fixture/"image.fltx").read_bytes(),b"interrupted data")
        self.assertEqual((fixture/"unrelated.bin").read_bytes(),bytes(range(256)))
        self.assertTrue((fixture/".owner").is_file())
        files=[]
        for name in ("image.fltx","unrelated.bin"):
            data=(fixture/name).read_bytes()
            self.assertEqual((exported/name).read_bytes(),data)
            files.append(dict(name=name,bytes=len(data),sha256=hashlib.sha256(data).hexdigest()))
        self.assertEqual(result["failure_fixture"],dict(directory=exported.name,files=files))
        self.assertEqual({path.name for path in exported.iterdir()},{"image.fltx","unrelated.bin"})

    def test_unconfirmed_child_cannot_export_failure_fixture(self):
        root=Path(tempfile.mkdtemp(prefix="flitzfs-retention-uncertain-"))
        self.addCleanup(root.rmdir)
        self.probe(root)
        report=root/"result.json"
        self.addCleanup(report.unlink,missing_ok=True)
        def time_out(binary,fixture,token,policy,phase,cut,states,*,retirements):
            self.write_fixture(fixture,b"uncertain fixture")
            retirements["recover"].update(state="unconfirmed",pid=123,error="TimeoutExpired")
            try:
                raise TimeoutError("fixture primary deadline")
            finally:
                raise subprocess.TimeoutExpired(["probe",token],5)
        with patch.object(campaign,"execute",side_effect=time_out), \
             patch.object(sys,"argv",[sys.argv[0],"--capture-failed-fixture","--build",str(root),"--output",str(report)]), \
             patch("builtins.print"),self.assertRaises(subprocess.TimeoutExpired):
            campaign.main()
        result=json.loads(report.read_bytes())
        self.assertFalse(result["complete"])
        self.assertEqual(result["error"],"TimeoutExpired: probe wait exceeded deadline")
        self.assertEqual(result["prior_error"],"TimeoutError: fixture primary deadline")
        self.assertNotIn("failure_fixture",result)
        self.assertFalse(report.with_suffix(".fixture").exists())
        self.assertIn("retirement unconfirmed",result["failure_fixture_error"])
        self.assertEqual(result["active_case"]["retirements"]["recover"]["state"],"unconfirmed")
        self.assertTrue((Path(result["active_case"]["retained_fixture_directory"])/"image.fltx").is_file())

    def test_completed_campaign_refuses_changed_probe_bytes(self):
        root=Path(tempfile.mkdtemp(prefix="flitzfs-probe-change-test-"))
        self.addCleanup(root.rmdir)
        probe=self.probe(root)
        initial=campaign.binary_identity(probe)

        def replay(binary,policy,phase,cut,known_states=None,*,active_case,expected_events=None):
            self.assertEqual(binary,probe.resolve())
            if cut is not None:
                with probe.open("r+b") as stream:
                    stream.write(b"X")
            return [{"op":"ack"}],dict(acknowledged=1,recovered=1,continued=2,forced_exit=1 if cut else None)

        report=root/"result.json"
        self.addCleanup(report.unlink,missing_ok=True)
        with patch.object(campaign,"case",side_effect=replay), \
             patch.object(sys,"argv",[sys.argv[0],"--build",str(root),"--output",str(report)]), \
             patch("builtins.print"),self.assertRaisesRegex(RuntimeError,"probe executable changed"):
            campaign.main()
        result=json.loads(report.read_bytes())
        self.assertFalse(result["complete"])
        self.assertEqual(result["cases"],result["planned_cases"])
        self.assertEqual(result["probe_binding"]["executable"],initial)
        self.assertNotEqual(campaign.binary_identity(probe),initial)
        self.assertNotIn("active_case",result)

    def test_capture_budget_refuses_large_witness_without_touching_original(self):
        root=Path(tempfile.mkdtemp(prefix="flitzfs-retention-budget-"))
        self.addCleanup(root.rmdir)
        image=root/"image.fltx"
        self.addCleanup(image.unlink,missing_ok=True)
        size=campaign.MAX_FIXTURE_BYTES+257
        with image.open("xb") as output:
            output.truncate(size)
        destination=root/"export"
        with self.assertRaisesRegex(RuntimeError,"fixture budget"):
            campaign.capture_failure(root,destination)
        self.assertFalse(destination.exists())
        self.assertEqual(image.stat().st_size,size)

    def test_trace_mismatch_preserves_the_fixture(self):
        active={}

        def different_trace(binary,fixture,token,policy,phase,cut,states,*,retirements):
            fake_completed_roles(retirements)
            self.write_fixture(fixture,b"different trace")
            return [{"op":"write-after"}],{"acknowledged":1}

        with patch.object(campaign,"execute",side_effect=different_trace), \
             self.assertRaisesRegex(RuntimeError,"fault trace changed"):
            campaign.case(Path("unused"),"raw","mutation",1,active_case=active,
                          expected_events=[{"op":"write-before"}])
        self.assertEqual((Path(active["retained_fixture_directory"])/"image.fltx").read_bytes(),b"different trace")

    def test_verified_case_releases_its_fixture(self):
        active={}
        paths=[]

        def successful(binary,fixture,token,policy,phase,cut,states,*,retirements):
            fake_completed_roles(retirements)
            paths.append(fixture)
            self.write_fixture(fixture,b"recovered data")
            return [{"op":"ack"}],{"acknowledged":1}

        with patch.object(campaign,"execute",side_effect=successful):
            events,result=campaign.case(Path("unused"),"raw","mutation",1,active_case=active,
                                        expected_events=[{"op":"ack"}])
        self.assertEqual(events,[{"op":"ack"}])
        self.assertEqual(result,{"acknowledged":1})
        self.assertEqual(active,{})
        self.assertEqual(len(paths),1)
        self.assertFalse(paths[0].exists())


def basic_reports():
    coverage=[]
    for policy in ("raw","auto"):
        for phase in BASIC_PHASES:
            events=[]
            def emit(op,offset=0,size=0,generation=0,digest=None):
                event=dict(event=len(events)+1,op=op,offset=offset,bytes=size,generation=generation)
                if digest is not None:
                    event["state_digest"]=digest
                events.append(event)
            emit("ack",generation=4,digest="a"*64)
            for offset,size in ((131072,128),(0,4096),(65536,4096)):
                emit("write-before",offset,size);emit("write-after",offset,size)
                emit("flush-before");emit("flush-after")
            emit("ack",generation=6,digest="b"*64)
            coverage.append(dict(policy=policy,phase=phase,events=events,
                completed=dict(acknowledged=6,forced_exit=None,recovered=6,continued=8,
                               state_digest="b"*64,continued_digest="c"*64)))
    results=[];ordinal=0
    for item in coverage:
        for cut,event in enumerate(item["events"],1):
            generation=6 if cut==len(item["events"]) else 5 if cut>=8 else 4
            results.append(dict(ordinal=ordinal,policy=item["policy"],phase=item["phase"],cut=cut,
                operation=event["op"],forced_exit=1,acknowledged=6 if cut==len(item["events"]) else 4,
                recovered=generation,continued=generation+2,state_digest=("a" if generation==4 else "b")*64,
                continued_digest="c"*64))
            ordinal+=1
    return [dict(schema=3,campaign="basic",commit="d"*40,platform="nt",complete=True,
                 partition=p,partitions=2,planned_cases=len(results),cases=len(results[p::2]),
                 coverage=copy.deepcopy(coverage),scope=BASIC_SCOPE,limits=campaign_limits(2),
                 elapsed_seconds=1,results=copy.deepcopy(results[p::2])) for p in range(2)]

class BasicCampaignReports(unittest.TestCase):
    def test_complete_digest_bound_union(self):
        data=basic_reports()
        for report in data:
            validate_basic_report(report)
        combined=merge_reports(list(reversed(data)))
        self.assertEqual(combined["schema"],3)
        self.assertEqual(combined["campaign"],"basic")
        self.assertEqual(combined["cases"],84)
        self.assertEqual([r["ordinal"] for r in combined["results"]],list(range(84)))

    def test_basic_incomplete_wrong_scope_or_digest_rejected(self):
        def reject(mutation):
            data=basic_reports();mutation(data)
            with self.assertRaises(RuntimeError):
                merge_reports(data)
        reject(lambda r:r[0]["results"][0].update(state_digest="b"*64))
        reject(lambda r:r[0]["results"][0].update(continued_digest="a"*64))
        reject(lambda r:r[0]["results"][0].update(continued_digest="bad"))
        reject(lambda r:r[0]["results"][0].update(acknowledged=6))
        reject(lambda r:r[0]["results"][0].update(recovered=True))
        reject(lambda r:r[0]["results"][0].update(cut=1.0))
        reject(lambda r:r[0]["results"][0].update(forced_exit=True))
        reject(lambda r:r[0]["results"].pop())
        reject(lambda r:r[0]["results"].append(copy.deepcopy(r[0]["results"][0])))
        reject(lambda r:r[0].update(complete="yes"))
        reject(lambda r:[x.update(campaign="legacy") for x in r])
        reject(lambda r:[x.update(scope="unbound") for x in r])
        reject(lambda r:[x.update(schema=2) for x in r])
        reject(lambda r:[x.update(platform="posix") for x in r])
        reject(lambda r:[x["limits"].update(cases=2048) for x in r])
        reject(lambda r:[x["limits"].update(event_bytes=1024) for x in r])
        reject(lambda r:[x["coverage"].pop() for x in r])
        reject(lambda r:[x["coverage"][0].update(phase="basic-update") for x in r])
        reject(lambda r:[x["coverage"][0]["completed"].update(state_digest="a"*64) for x in r])
        reject(lambda r:[x["coverage"][0]["completed"].update(continued=6) for x in r])
        reject(lambda r:[x["coverage"][0]["events"][0].update(state_digest="b"*64) for x in r])
        reject(lambda r:[x["coverage"][0]["events"][0].update(source_digest="e"*64) for x in r])
        reject(lambda r:[x["coverage"][0]["events"][1].update(bytes=65537) for x in r])
        reject(lambda r:[x["coverage"][0]["events"][2].update(offset=0) for x in r])
        reject(lambda r:[x["coverage"][0]["events"][1].update(event=True) for x in r])
        reject(lambda r:[x["coverage"][0]["events"][1].update(state_digest="e"*64) for x in r])
        # Remove a whole barrier pair while relabelling the remaining trace.
        # A matching inventory alone must not make two barriers a valid commit.
        def remove_barrier(data):
            for report in data:
                del report["coverage"][0]["events"][3:5]
                for i,event in enumerate(report["coverage"][0]["events"],1):
                    event["event"]=i
        reject(remove_barrier)


def dense_reports():
    data=basic_reports()
    for report in data:
        report.update(schema=4,campaign="dense",scope=DENSE_SCOPE,root=3,unit=4096)
        for entry in report["coverage"]:
            entry["phase"]="dense-"+entry["phase"]
            entry["completed"].update(root=3,unit=4096)
            for event in entry["events"]:
                if event["op"]=="ack":
                    event.update(root=3,unit=4096)
        for row in report["results"]:
            row.update(phase="dense-"+row["phase"],root=3,unit=4096)
    return data

class CompactCampaignReports(unittest.TestCase):
    def test_separate_actual_geometry_and_complete_union(self):
        data=dense_reports()
        for report in data:
            validate_basic_report(report)
        merged=merge_reports(data)
        self.assertEqual((merged["schema"],merged["campaign"],merged["root"],merged["unit"]),(4,"dense",3,4096))
        self.assertEqual(merged["cases"],84)
        self.assertEqual([entry["phase"] for entry in merged["coverage"]],list(DENSE_PHASES)*2)
        # Geometry evidence does not enlarge the existing 256-byte IPC cap.
        self.assertLessEqual(len(json.dumps(dict(recovered=6,continued=10,state_digest="a"*64,
            continued_digest="b"*64,root=3,unit=4096)).encode())+1,256)

    def test_missing_mixed_relabelled_geometry_or_campaign_rejected(self):
        def reject(mutation):
            data=dense_reports();mutation(data)
            with self.assertRaises(RuntimeError):
                merge_reports(data)
        reject(lambda r:r.__setitem__(1,basic_reports()[1]))
        reject(lambda r:[x.pop("unit") for x in r])
        reject(lambda r:[x.update(root=2) for x in r])
        reject(lambda r:[x.update(unit=True) for x in r])
        reject(lambda r:[x.update(schema=3,campaign="basic",scope=BASIC_SCOPE) for x in r])
        reject(lambda r:[x["coverage"][0]["events"][0].pop("root") for x in r])
        reject(lambda r:[x["coverage"][0]["events"][-1].update(unit=65536) for x in r])
        reject(lambda r:[x["coverage"][0]["completed"].update(root=2) for x in r])
        reject(lambda r:r[0]["results"][0].pop("unit"))
        reject(lambda r:r[0]["results"][0].update(root=True))
        reject(lambda r:r[0]["results"][0].update(unit=4096.0))
        reject(lambda r:[x["coverage"][0].update(phase="basic-upgrade") for x in r])
        reject(lambda r:[x["coverage"].pop() for x in r])
        reject(lambda r:r[0]["results"].pop())
        reject(lambda r:r[1]["results"].append(copy.deepcopy(r[1]["results"][0])))
        reject(lambda r:r[0]["results"][0].update(forced_exit=0))
        reject(lambda r:r[0]["results"][0].update(state_digest="b"*64))
        reject(lambda r:[x["limits"].update(event_bytes=512) for x in r])
        # A legacy fixed-layout report cannot be promoted by only changing its
        # top-level campaign label: every actual acknowledgement/result is bound.
        data=basic_reports()
        for report in data:
            report.update(schema=4,campaign="dense",scope=DENSE_SCOPE,root=3,unit=4096)
            for entry in report["coverage"]:
                entry["phase"]="dense-"+entry["phase"]
            for row in report["results"]:
                row["phase"]="dense-"+row["phase"]
        with self.assertRaises(RuntimeError):
            merge_reports(data)

def four_reports():
    coverage=[];results=[];ordinal=0
    def returned(ack,high,forced):
        return dict(acknowledged=ack,recovered=high,continued=high+1,forced_exit=forced,
            retirement=dict(writer_exit=0 if forced is None else forced,recovery_exit=0,
                writer_reader_retired=True,recovery_reader_retired=True))
    for policy in ("raw","auto"):
        for phase in LEGACY_PHASES:
            low,high=(6,8) if phase=="compact" else (4,6) if phase=="files" else (2,4) if phase=="checkpoint" else (1,2)
            events=[]
            def emit(op,offset=0,size=0,generation=0):
                e=dict(event=len(events)+1,op=op,offset=offset,bytes=size,generation=generation)
                if phase=="compact" and op=="ack":e["source_digest"]="c"*64
                events.append(e)
            emit("ack",generation=low)
            # Original legacy trace does not impose basic's 64 KiB write cap.
            emit("write-before",65536,131072);emit("write-after",65536,131072)
            emit("flush-before");emit("flush-after");emit("ack",generation=high)
            coverage.append(dict(policy=policy,phase=phase,events=events,completed=returned(high,high,None)))
            for cut,e in enumerate(events,1):
                ack=high if cut==len(events) else low
                results.append(dict(policy=policy,phase=phase,cut=cut,ordinal=ordinal,
                    operation=e["op"],**returned(ack,ack,1)))
                ordinal+=1
    return [dict(schema=2,commit="a"*40,platform="nt",complete=True,partition=p,partitions=4,
        planned_cases=len(results),cases=len(results[p::4]),coverage=copy.deepcopy(coverage),
        scope=LEGACY_SCOPE,limits=campaign_limits(4),elapsed_seconds=1,
        probe_binding=dict(checkout_tree="b"*40,executable=dict(bytes=19,sha256="c"*64)),
        results=copy.deepcopy(results[p::4])) for p in range(4)]

class FourLegacyReports(unittest.TestCase):
    def test_complete_ordered_union_and_old_two_guide(self):
        data=four_reports()
        for row in data:campaign.validate_four_legacy_report(row)
        result=merge_reports([data[2],data[0],data[3],data[1]])
        self.assertEqual(result["partitions"],4)
        self.assertEqual(result["cases"],60)
        self.assertEqual([x["ordinal"] for x in result["results"]],list(range(60)))
        self.assertIsNone(result["partition"])
        self.assertEqual(merge_reports(reports())["cases"],4)

    def test_four_missing_mixed_or_invalid_trace_refused(self):
        def reject(mutation):
            data=four_reports();mutation(data)
            with self.assertRaises(RuntimeError):merge_reports(data)
        reject(lambda r:r.pop())
        reject(lambda r:r[1].update(partition=0))
        reject(lambda r:r[1].update(partition=True))
        reject(lambda r:r[1].update(partitions=2))
        reject(lambda r:r[1].update(complete=1))
        reject(lambda r:r[1].update(elapsed_seconds=181))
        reject(lambda r:r[1].update(elapsed_seconds=True))
        reject(lambda r:[x.pop("probe_binding") for x in r])
        reject(lambda r:r[1]["probe_binding"].update(checkout_tree="d"*40))
        reject(lambda r:[x["limits"].update(partition_seconds=181) for x in r])
        reject(lambda r:[x["coverage"].pop() for x in r])
        reject(lambda r:[x["coverage"][1].update(phase="mutation") for x in r])
        reject(lambda r:[x["coverage"][0]["events"][1].update(event=99) for x in r])
        reject(lambda r:[x["coverage"][0]["events"][2].update(bytes=131071) for x in r])
        reject(lambda r:[x["coverage"][0]["events"][3].update(offset=1) for x in r])
        reject(lambda r:[x["coverage"][0]["events"][i].update(offset=campaign.MAX_FIXTURE_BYTES,bytes=1) for x in r for i in (1,2)])
        def replace_pair(reports,indices,kind,offset,size):
            for report in reports:
                for index,suffix in zip(indices,("before","after")):
                    operation=kind+"-"+suffix
                    report["coverage"][0]["events"][index].update(op=operation,offset=offset,bytes=size)
                    for row in report["results"]:
                        if row["policy"]=="raw" and row["phase"]=="mutation" and row["cut"]==index+1:
                            row["operation"]=operation
        reject(lambda r:replace_pair(r,(1,2),"flush",0,0))
        reject(lambda r:replace_pair(r,(3,4),"write",0,1))
        reject(lambda r:[x["coverage"][0]["events"][-1].update(generation=1) for x in r])
        reject(lambda r:[x["coverage"][3]["events"][-1].update(source_digest="d"*64) for x in r])
        reject(lambda r:[x["coverage"][0]["completed"].update(forced_exit=1) for x in r])
        reject(lambda r:[x["coverage"][0]["completed"]["retirement"].update(recovery_exit=1) for x in r])
        reject(lambda r:r[0]["results"].pop())
        reject(lambda r:r[0]["results"].append(copy.deepcopy(r[0]["results"][0])))
        reject(lambda r:r[1]["results"][0].update(ordinal=0))
        reject(lambda r:r[0]["results"][0].update(acknowledged=2))
        reject(lambda r:r[0]["results"][0].update(recovered=3))
        reject(lambda r:r[0]["results"][0].update(forced_exit=0))
        reject(lambda r:r[0]["results"][0].update(forced_exit=True))
        reject(lambda r:r[0]["results"][0].pop("retirement"))
        reject(lambda r:r[0]["results"][0]["retirement"].update(writer_reader_retired=False))
        reject(lambda r:r[0]["results"][0]["retirement"].update(writer_exit=2))
        reject(lambda r:r[0]["results"][0].update(unit=4096))

    def test_bounded_report_reader_rejects_duplicate_and_nonregular(self):
        with tempfile.TemporaryDirectory(prefix="flitzfs-shard-reader-") as root:
            path=Path(root)/"report.json"
            path.write_bytes(b'{"a":1}')
            self.assertEqual(campaign.read_bounded_report(path),{"a":1})
            path.write_bytes(b'{"a":1,"a":2}')
            with self.assertRaisesRegex(RuntimeError,"duplicate"):
                campaign.read_bounded_report(path)
            with self.assertRaisesRegex(RuntimeError,"budget/type"):
                campaign.read_bounded_report(Path(root))
            with path.open("wb") as stream:stream.truncate(4*1024*1024+1)
            with self.assertRaisesRegex(RuntimeError,"budget/type"):
                campaign.read_bounded_report(path)

class FileObservationTests(unittest.TestCase):
    def test_windows_path_and_handle_keep_distinct_ctime_domains(self):
        def info(**changes):
            fields=dict(st_mode=stat.S_IFREG|0o600,st_dev=12,st_ino=34,st_size=5,
                        st_mtime_ns=300,st_birthtime_ns=100,st_file_attributes=32,
                        st_ctime_ns=100)
            fields.update(changes)
            return SimpleNamespace(**fields)
        def observation(**changes):
            return campaign.file_observation(info(**changes),windows=True)
        path=observation()
        held=observation(st_ctime_ns=200)
        self.assertTrue(campaign.same_observed_file(path,held,windows=True))
        self.assertNotEqual(path,held)
        self.assertNotEqual(held,observation(st_ctime_ns=201))
        self.assertNotEqual(path,observation(st_ctime_ns=101))
        for key,value in (("st_dev",13),("st_ino",35),("st_size",6),
                          ("st_mtime_ns",301),("st_birthtime_ns",101),("st_file_attributes",1)):
            with self.subTest(field=key):
                self.assertFalse(campaign.same_observed_file(path,observation(**{key:value}),windows=True))
        for changes in (dict(st_ino=0),dict(st_dev=-1),dict(st_birthtime_ns=None),
                        dict(st_file_attributes=stat.FILE_ATTRIBUTE_REPARSE_POINT),
                        dict(st_file_attributes=None),dict(st_mode=stat.S_IFDIR)):
            self.assertIsNone(observation(**changes))
        self.assertFalse(campaign.same_observed_file(path,None,windows=True))
        # POSIX keeps the original cross-API ctime check, too.
        self.assertFalse(campaign.same_observed_file(
            campaign.file_observation(info(),windows=False),
            campaign.file_observation(info(st_ctime_ns=200),windows=False),windows=False))

    def test_actual_stable_reader_and_held_file_change(self):
        with tempfile.TemporaryDirectory(prefix="flitzfs-shard-held-") as root:
            path=Path(root)/"report.json"
            path.write_bytes(b'{"a":1}')
            self.assertEqual(campaign.read_bounded_report(path),{"a":1})
            actual_fstat=os.fstat
            observed=[]
            def changed(fd):
                if len(observed)==1:
                    # Only the owned synthetic file; keep its actual byte content.
                    baseline=observed[0]
                    os.utime(path,ns=(baseline.st_atime_ns,baseline.st_mtime_ns+10_000_000_000))
                current=actual_fstat(fd)
                observed.append(current)
                return current
            with patch.object(campaign.os,"fstat",side_effect=changed), \
                 self.assertRaisesRegex(RuntimeError,"changed during read"):
                campaign.read_bounded_report(path)
            self.assertEqual(len(observed),2)
            self.assertNotEqual(observed[0].st_mtime_ns,observed[1].st_mtime_ns)
            self.assertEqual(path.read_bytes(),b'{"a":1}')

class FakeStream:
    def __init__(self):self.closed=False
    def close(self):self.closed=True

class FakeProbeProcess:
    def __init__(self,*,missing_pipe=False,wait_error=False,kill_race=False):
        self.pid=123;self.code=None;self.killed=0;self.waited=0
        self.stdin=None if missing_pipe else FakeStream()
        self.stdout=FakeStream()
        self.wait_error=wait_error;self.kill_race=kill_race
    def poll(self):return self.code
    def kill(self):
        self.killed+=1
        self.code=0 if self.kill_race else 1
        if self.kill_race:raise OSError("fake already exited")
    def wait(self,timeout):
        self.waited+=1
        if self.wait_error:raise subprocess.TimeoutExpired("fake",timeout)
        return self.code

class FakeProbeThread:
    def __init__(self,*,start_error=False,remain_alive=False):
        self.start_error=start_error;self.remain_alive=remain_alive
        self.started=False;self.joined=False
    def start(self):
        if self.start_error:raise RuntimeError("fake reader start uncertain")
        self.started=True
    def join(self,timeout):self.joined=True
    def is_alive(self):return self.remain_alive

class DirectRetirement(unittest.TestCase):
    # These are inert actor-shape controls. Popen and Thread are patched;
    # neither a native process nor a real output-reader thread is created.
    args=["probe","write","root","token","raw","mutation","0"]
    def test_held_wait_and_reader_retirement(self):
        receipt=campaign.new_retirements()["writer"]
        process=FakeProbeProcess();thread=FakeProbeThread()
        with patch.object(campaign.subprocess,"Popen",return_value=process),patch.object(campaign.threading,"Thread",return_value=thread):
            child=campaign.Child(self.args,receipt)
            child.close()
        self.assertTrue(campaign.retired_role(receipt,reader_required=True))
        self.assertEqual((process.killed,process.waited,receipt["returncode"]),(1,1,1))
        self.assertTrue(thread.joined and process.stdin.closed and process.stdout.closed)
        with self.assertRaisesRegex(RuntimeError,"repeated"):child.close()

    def test_missing_pipe_constructor_retired_before_capture(self):
        receipt=campaign.new_retirements()["writer"]
        process=FakeProbeProcess(missing_pipe=True)
        with patch.object(campaign.subprocess,"Popen",return_value=process),self.assertRaisesRegex(RuntimeError,"pipe ownership"):
            campaign.Child(self.args,receipt)
        self.assertTrue(campaign.retired_role(receipt))
        self.assertFalse(campaign.retired_role(receipt,reader_required=True))
        self.assertEqual((process.killed,process.waited),(1,1))
        self.assertTrue(process.stdout.closed)

    def test_launch_or_reader_start_uncertainty_is_not_retired(self):
        receipt=campaign.new_retirements()["writer"]
        with patch.object(campaign.subprocess,"Popen",side_effect=OSError("fake launch unconfirmed")),self.assertRaises(OSError):
            campaign.Child(self.args,receipt)
        self.assertEqual(receipt["state"],"unconfirmed")
        self.assertFalse(campaign.retired_role(receipt))
        receipt=campaign.new_retirements()["writer"]
        process=FakeProbeProcess();thread=FakeProbeThread(start_error=True)
        with patch.object(campaign.subprocess,"Popen",return_value=process),patch.object(campaign.threading,"Thread",return_value=thread),self.assertRaisesRegex(RuntimeError,"creation unconfirmed"):
            campaign.Child(self.args,receipt)
        self.assertEqual(receipt["state"],"unconfirmed")
        self.assertFalse(campaign.retired_role(receipt))
        self.assertEqual((process.killed,process.waited),(1,1))

    def test_wait_or_reader_join_failure_holds(self):
        for process,thread in ((FakeProbeProcess(wait_error=True),FakeProbeThread()),
                               (FakeProbeProcess(),FakeProbeThread(remain_alive=True))):
            with self.subTest(wait_error=process.wait_error):
                receipt=campaign.new_retirements()["writer"]
                with patch.object(campaign.subprocess,"Popen",return_value=process),patch.object(campaign.threading,"Thread",return_value=thread):
                    child=campaign.Child(self.args,receipt)
                    with self.assertRaises((subprocess.TimeoutExpired,RuntimeError)):child.close()
                self.assertEqual(receipt["state"],"unconfirmed")
                self.assertFalse(campaign.retirement_safe({"writer":receipt,"recover":{"state":"not_started"}}))
                self.assertFalse(process.stdout.closed)

    def test_kill_race_still_requires_real_terminal_wait(self):
        receipt=campaign.new_retirements()["writer"]
        process=FakeProbeProcess(kill_race=True);thread=FakeProbeThread()
        with patch.object(campaign.subprocess,"Popen",return_value=process),patch.object(campaign.threading,"Thread",return_value=thread):
            child=campaign.Child(self.args,receipt)
            child.close()
        self.assertEqual(receipt["kill_error"],"OSError")
        self.assertEqual((process.killed,process.waited,receipt["returncode"]),(1,1,0))
        self.assertTrue(campaign.retired_role(receipt,reader_required=True))

if __name__=="__main__":
    unittest.main()
