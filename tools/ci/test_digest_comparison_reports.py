#!/usr/bin/env python3
"""Digest comparison report and child cleanup regressions."""
import copy
import sys
import threading
import unittest
from unittest.mock import patch
import compare_digest_acceleration as subject
from compare_digest_acceleration import micro,validate_stdio

def report(policy="auto"):
    return dict(schema=1,complete=True,backend="windows-x64-upstream-asm" if policy=="auto" else "portable",
                degree=8 if policy=="auto" else 1,samples=[
        dict(bytes=size,sample=sample,mode=mode,hashed_bytes=8388608,ms=1.5)
        for size in (4096,65536,1048576) for sample in range(5)
        for mode in ("scalar-oracle","production")])

class Reports(unittest.TestCase):
    def test_binary_transport_probe(self):
        payload=bytes((0,10,13,10,26,128,255));text=payload.replace(b"\n",b"\r\n")
        for default in (payload,text):
            value=validate_stdio(default,text,payload)
            self.assertTrue(value["complete"])
            self.assertEqual(value["binary_bytes"],7)
        for args in ((text,text,text),(payload,payload,payload),(b"wrong",text,payload)):
            with self.assertRaises(RuntimeError):
                validate_stdio(*args)

    def test_complete_auto_and_scalar(self):
        for policy in ("auto","scalar"):
            value=report(policy)
            self.assertIs(micro(value,policy),value)
    def test_missing_relabelled_unsafe_or_duplicate(self):
        def reject(change):
            value=report();change(value)
            with self.assertRaises(RuntimeError):
                micro(value,"auto")
        reject(lambda v:v.update(schema=True))
        reject(lambda v:v.update(complete=1))
        reject(lambda v:v.update(backend="portable"))
        reject(lambda v:v.update(degree=1))
        reject(lambda v:v["samples"].pop())
        reject(lambda v:v["samples"].__setitem__(1,copy.deepcopy(v["samples"][0])))
        reject(lambda v:v["samples"][0].update(sample=False))
        reject(lambda v:v["samples"][0].update(bytes=4096.0))
        reject(lambda v:v["samples"][0].update(hashed_bytes=1))
        reject(lambda v:v["samples"][0].update(ms=float("nan")))
        reject(lambda v:v["samples"][0].update(ms=float("inf")))
        reject(lambda v:v["samples"][0].update(ms=-1))
        reject(lambda v:v["samples"][0].update(mode="other"))
        value=report("scalar");value["degree"]=True
        with self.assertRaises(RuntimeError):
            micro(value,"scalar")

    def test_exact_transaction_byte_counts(self):
        valid=dict(logical_bytes=4194304,physical_bytes=8192,active_payload_bytes=0,
                   write_ms=1.5,read_verify_ms=2,reopen_verify_ms=3)
        subject.validate_transaction(valid,8192)
        for name,value in (("logical_bytes",4194304.0),("physical_bytes",8192.0),
                           ("active_payload_bytes",True),("active_payload_bytes",-1),
                           ("active_payload_bytes",float("nan")),("active_payload_bytes",4194305)):
            with self.subTest(field=name,value=value),self.assertRaisesRegex(RuntimeError,"payload bounds"):
                subject.validate_transaction({**valid,name:value},8192)
        with self.assertRaisesRegex(RuntimeError,"geometry differs"):
            subject.validate_transaction(valid,8193)

    def test_only_historical_raw_report_can_omit_payload_bytes(self):
        legacy=dict(logical_bytes=4194304,physical_bytes=4202496,
                    write_ms=1.5,read_verify_ms=2,reopen_verify_ms=3)
        with self.assertRaisesRegex(RuntimeError,"payload bounds"):
            subject.validate_transaction(legacy)
        accepted=subject.validate_transaction(legacy,historical_raw=True)
        self.assertEqual(accepted["active_payload_bytes"],legacy["logical_bytes"])
        self.assertNotIn("active_payload_bytes",legacy)
        with self.assertRaisesRegex(RuntimeError,"timing fields"):
            subject.validate_transaction({**legacy,"write_ms":float("inf")},historical_raw=True)

    def test_second_reader_start_failure_retires_owned_child(self):
        open_child=subject.subprocess.Popen
        start_reader=threading.Thread.start
        children=[]
        started=[]

        def capture_child(*args,**kwargs):
            child=open_child(*args,**kwargs)
            children.append(child)
            return child

        def fail_second_reader(thread):
            if started:
                raise RuntimeError("reader unavailable")
            start_reader(thread)
            started.append(thread)

        try:
            with patch.object(subject.subprocess,"Popen",side_effect=capture_child), \
                 patch.object(threading.Thread,"start",fail_second_reader), \
                 self.assertRaisesRegex(RuntimeError,"reader unavailable"):
                subject.run(sys.executable,"-I","-c","import time; time.sleep(10)")
            self.assertEqual(len(children),1)
            self.assertIsNotNone(children[0].poll())
            self.assertFalse(started[0].is_alive())
            self.assertTrue(children[0].stdout.closed and children[0].stderr.closed)
        finally:
            for child in children:
                if child.poll() is None:
                    child.kill()
                child.wait(timeout=5)
                for stream in (child.stdout,child.stderr):
                    stream.close()

if __name__=="__main__":
    unittest.main()
