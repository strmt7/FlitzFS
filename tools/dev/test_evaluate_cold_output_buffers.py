"""Refuse altered cold recipe, price, completeness or buffer-capacity receipts."""
import unittest
from evaluate_cold_output_buffers import validate_arm


class ColdOutputBuffers(unittest.TestCase):
    def test_exact_trial_and_capacity(self):
        prior=dict(unit=4096,arm="grouped",baseline=65536,ordinary_cold=57344,data_records=2,
                   ordinary_before=1000,ordinary_after=900)
        summary=dict(unit=4096,arm="grouped",baseline=65536,cold=57344,records=2,attempted=2,
                     wins=1,calls=8,stored_saved=100,exact=1)
        records=[dict(object=1,logical=2048,old=600,stored=500,calls=6,codec=5,level=13,limit=550,digest="a"*64,exact=1),
                 dict(object=2,logical=2048,old=400,stored=400,calls=2,codec=0,level=0,limit=0,digest="0"*64,exact=1)]
        capacity=dict(winner_capacity=550,largest_winner=550,growths=3,peak_output=1100,exact=1)
        timing=dict(full_ticks=10,replay_ticks=3,ticks_per_second=1000000)
        validate_arm(summary,records,capacity,timing,prior,True)
        for key,value in (("growths",7),("peak_output",1200),("winner_capacity",499)):
            with self.subTest(key=key),self.assertRaises(ValueError):
                validate_arm(summary,records,dict(capacity,**{key:value}),timing,prior,True)
        for key,value in (("digest","0"*64),("limit",500),("codec",4)):
            with self.subTest(key=key),self.assertRaises(ValueError):
                validate_arm(summary,[dict(records[0],**{key:value}),records[1]],capacity,timing,prior,True)


if __name__=="__main__":unittest.main()
