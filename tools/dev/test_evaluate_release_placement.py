"""Ownership, capacity and dependency controls for the region shadow."""

from pathlib import Path
from tempfile import TemporaryDirectory
import unittest

from evaluate_release_placement import Regions, compare, fields, simulate


class RegionShadow(unittest.TestCase):
    def test_reserve_and_exact_live_copy(self):
        regions=Regions(10,3,1)
        self.assertTrue(regions.append("a",4,0))
        self.assertTrue(regions.append("b",4,0))
        self.assertTrue(regions.append("c",6,0))
        regions.release("a")
        self.assertTrue(regions.append("d",5,0))
        self.assertEqual(regions.copy_bytes,4)
        self.assertEqual(regions.copy_records,1)
        self.assertEqual(regions.peak,3)
        self.assertEqual(set(regions.location),{"b","c","d"})

    def test_no_same_publication_release_credit(self):
        a=("i",0,1,10,20,1,8,1)
        b=("i",0,2,30,40,1,8,1)
        c=("i",0,3,50,60,1,8,1)
        row=dict(kind=1,inode=1,block=0,base=0,object=1)
        events=[dict(edits=0),dict(edits=1)]
        lives={k:dict(charge=9,birth=0 if k!=c else 1,released=1 if k==a else None,
                      cls=(1,1,0,0,1)) for k in (a,b,c)}
        result=simulate(events,[{a:row,b:row},{b:row,c:row}],lives,10,3,1,"single")
        self.assertFalse(result["admitted"])
        self.assertEqual(result["failure_event"],1)
        self.assertEqual(result["new_bytes"],18)

    def test_missing_dependency_is_refused(self):
        with TemporaryDirectory() as tmp:
            p=Path(tmp)/"bad.census.log"
            edits=0;event=0;lines=[]
            for cycle in range(1,9):
                phases=[0]+([1]*8 if cycle<=4 else [])+[2,3]
                for phase in phases:
                    edits+=phase==1
                    pin=int(phase in (0,1))
                    lines.extend((
                        f"release_event event={event} phase={phase} cycle={cycle} edits={edits} edited=-1 "
                        f"logical={edits*3119} file=65536 owned=65536 reusable=0 pinned={pin} records=1",
                        f"release_record event={event} image=0000 begin=0 object=1 primary=128 peer=4224 "
                        f"header=128 stored=10 stream=4096 protected=276 mask={1+16*pin} kind=2 inode=2 "
                        "block=0 base=5 generation=1",
                        f"release_metadata event={event} count=0 protected=0"))
                    event+=1
            p.write_text("\n".join(lines)+"\n")
            with self.assertRaisesRegex(ValueError,"lacks observed base"):
                compare(p)

    def test_identity_is_not_numeric(self):
        self.assertEqual(fields("record image=000000 object=1"),{"image":"000000","object":1})


if __name__=="__main__":
    unittest.main()
