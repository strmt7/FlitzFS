"""Check exact group portfolio closure and frozen fixture reconstruction."""
import hashlib
import unittest

from build_group_section_corpus import encode_order, rebuild
from evaluate_group_section_placement import validate_group, validate_profile


class SectionPlacement(unittest.TestCase):
    def test_exact_group_and_image_frontier(self):
        group=dict(base=3,members=4,shared_bytes=32000,original=8000,same=7800,heuristic=7900,
                   tail=7600,head=8100,control=7800,best=7600,original_base=6000,control_base=5500,
                   best_base=5000,exact=1)
        costs=validate_group(group)
        self.assertEqual(costs["any_wins"],1)
        summary=dict(costs,selected_end=65536,original_end=61440,control_end=61440,tail_end=57344,
                     head_end=61440,best_end=57344,exact=1,arm="grouped",unit=4096,packed=0,packed_members=0)
        previous=dict(arm="grouped",unit=4096,original=65536,bases=1,grouped_records=4)
        self.assertEqual(validate_profile(summary,[group],previous),costs)
        with self.assertRaises(ValueError):validate_group(dict(group,best=7500))
        with self.assertRaises(ValueError):validate_group(dict(group,tail=-1))
        with self.assertRaises(ValueError):validate_profile(dict(summary,best_end=65536),[group],previous)
        with self.assertRaises(ValueError):validate_profile(summary,[group],dict(previous,bases=2))

    def test_frozen_fixture_and_drift_refusal(self):
        records=[];payloads={}
        for index in range(30):
            tag=f"v{index%3}";path=f"lib/{index//3}.c";name=f"zstd/{tag}/{path}";body=bytes([index])*8
            records.append(dict(name=name,publisher="meta/zstd",commit="1"*40,path=path,tag=tag,bytes=len(body),
                                sha256=hashlib.sha256(body).hexdigest()))
            payloads[name]=body
        fixtures={}
        for order in ("version-major","family-major"):
            data=encode_order(records,payloads,order)
            fixtures[order]=dict(bytes=len(data),sha256=hashlib.sha256(data).hexdigest())
        self.assertNotEqual(fixtures["version-major"]["sha256"],fixtures["family-major"]["sha256"])
        manifest=dict(records=records,fixtures=fixtures)
        result=rebuild(manifest,lambda record,published,size:payloads[record["name"]])
        self.assertEqual(hashlib.sha256(result["version-major"]).hexdigest(),fixtures["version-major"]["sha256"])
        with self.assertRaises(ValueError):rebuild(manifest,lambda record,published,size:b"changed!")
        with self.assertRaises(ValueError):encode_order(records,payloads,"unknown")


if __name__ == "__main__":
    unittest.main()
