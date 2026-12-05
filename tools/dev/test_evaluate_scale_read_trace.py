"""Controls for exact selected-scale read receipts and signed provider costs."""

import unittest

from evaluate_scale_read_trace import MODES, TRACES, compare, traces


def receipt():
    rows=[]
    for mode in MODES:
        for trace in TRACES:
            requests=16 if trace=="whole" else 256
            logical=requests*(65536 if trace=="whole" else 128)
            rows.append(f"read_trace arm=selected mode={mode} trace={trace} requests={requests} logical_bytes={logical} "
                        f"open_read_bytes=100 open_read_calls=2 open_write_bytes=0 open_fences={int(mode=='retained')} "
                        "range_read_bytes=200 range_read_calls=3 range_write_bytes=0 range_fences=0 exact=1")
    return ("\n".join(rows)+"\n").encode()


class TestScaleReadTrace(unittest.TestCase):
    def test_complete_read_only_matrix(self):
        self.assertEqual(len(traces(receipt(),8)),12)
        with self.assertRaises(ValueError):
            traces(b"\n".join(receipt().splitlines()[1:])+b"\n",8)
        for key in (b"open_write_bytes",b"open_fences",b"range_write_bytes",b"range_fences",b"exact"):
            old=key+(b"=1" if key==b"exact" else b"=0")
            new=key+(b"=0" if key==b"exact" else b"=1")
            with self.subTest(key=key),self.assertRaises(ValueError):
                traces(receipt().replace(old,new,1),8)

    def test_signed_open_and_range_savings(self):
        eager=traces(receipt(),8)
        delayed=traces(receipt().replace(b"range_read_bytes=200",b"range_read_bytes=190",1)
                      .replace(b"open_read_bytes=100",b"open_read_bytes=110",1),8)
        result=compare(eager,delayed,"related")
        self.assertEqual(result["direct/whole"]["range_read_bytes"],10)
        self.assertEqual(result["direct/whole"]["open_read_bytes"],-10)
        with self.assertRaises(ValueError):
            compare(eager,delayed,"unrelated")

    def test_logical_scope_refusal(self):
        with self.assertRaises(ValueError):
            traces(receipt().replace(b"requests=16",b"requests=15",1),8)
        with self.assertRaises(ValueError):
            traces(receipt().replace(b"logical_bytes=1048576",b"logical_bytes=1000000",1),8)
        with self.assertRaises(ValueError):
            traces(receipt()+receipt().splitlines()[0]+b"\n",8)


if __name__=="__main__":
    unittest.main()
