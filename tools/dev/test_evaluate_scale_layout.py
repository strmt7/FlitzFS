"""Controls for physical charge and selected dependency reconciliation."""

import unittest

from evaluate_scale_layout import compare, read_layout
from test_evaluate_numeric_scale import receipt


def sample():
    """Two members, one exact base and reconciled mirrored record charges."""
    profile=receipt(policy="ordinal_history").replace(b"families=32 members_per_family=4",b"families=1 members_per_family=2")
    profile=profile.replace(b"files=128",b"files=2").replace(b"logical_bytes=8388608",b"logical_bytes=131072")
    profile=profile.replace(b"members=0 bases=0",b"members=2 bases=1")
    return (b"scale_layout image=16384 data_payload=600 metadata_payload=100 overhead=15684 data_marginal=4096 objects=4\n"
            b"scale_member family=0 member=0 object=101 method=1 base=103 frame_bytes=152 stored=50\n"
            b"scale_member family=0 member=1 object=102 method=4 base=103 frame_bytes=220 stored=100\n"
            b"scale_base object=103 stored=150 base_digest="+b"b"*64+
            b" source_family=0 source_member=0 families=1 family=0\n"
            b"scale_family family=0 objects=3 mirrored_payload=600 marginal=4096\n"+profile)


class TestScaleLayout(unittest.TestCase):
    def test_exact_same_base_member_delta(self):
        eager=read_layout(sample())
        delayed=read_layout(sample().replace(b"method=4",b"method=6").replace(b"stored=100",b"stored=150")
            .replace(b"data_payload=600",b"data_payload=700").replace(b"mirrored_payload=600",b"mirrored_payload=700")
            .replace(b"overhead=15684",b"overhead=15584").replace(b"policy=ordinal_history",b"policy=ordinal_deferred"))
        result=compare(eager,delayed)
        self.assertEqual(result["complete_delta"],0)
        self.assertEqual(result["base_payload_delta"],0)
        self.assertEqual(result["member_payload_delta"],100)
        self.assertEqual(result["base_digest_changed"],0)

    def test_invalid_inventory_or_charge(self):
        for old,new in ((b"base=103",b"base=104"),(b"member=1",b"member=0"),(b"object=102",b"object=101"),
            (b"source_member=0",b"source_member=2"),(b"mirrored_payload=600",b"mirrored_payload=601"),
            (b"overhead=15684",b"overhead=1"),(b"stored=50",b"stored=200"),
            (b"cpu_exact=1",b"cpu_exact=0"),(b"families=1 family=0",b"families=2 family=0")):
            with self.subTest(old=old,new=new),self.assertRaises(ValueError):
                read_layout(sample().replace(old,new))

    def test_scope_mismatch(self):
        with self.assertRaises(ValueError):
            compare(read_layout(sample()),read_layout(sample().replace(b"order=clustered",b"order=spread")))

    def test_signed_complete_and_base_digest_change(self):
        eager=read_layout(sample())
        delayed=read_layout(sample().replace(b"grouped=16384",b"grouped=20480")
            .replace(b"image=16384",b"image=20480").replace(b"overhead=15684",b"overhead=19780")
            .replace(b"b"*64,b"c"*64))
        result=compare(eager,delayed)
        self.assertEqual(result["complete_delta"],4096)
        self.assertEqual(result["base_digest_changed"],1)
        self.assertEqual(compare(delayed,eager)["complete_delta"],-4096)


if __name__=="__main__":
    unittest.main()
