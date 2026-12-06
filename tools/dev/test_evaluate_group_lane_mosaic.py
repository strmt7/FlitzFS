"""Reject unsupported mosaic selection, missing groups, and capability/price drift."""
import unittest
from evaluate_group_lane_mosaic import validate


class LaneMosaic(unittest.TestCase):
    def test_actual_portfolio(self):
        group=dict(base=21,members=3,original=1000,control=950,whole=800,blocked=900,best=800,
                   base_control=500,base_best=480,whole_lanes=1,block_lanes=3,whole_score=16,block_score=48,
                   whole_zero=0,block_zero=1,whole_valid=1,block_valid=1,capability_control=6,capability_whole=8,
                   capability_blocked=7,capability_best=8,exact=1)
        summary=dict(unit=4096,bases=1,members=3,packed=0,packed_members=0,whole_trials=1,block_trials=1,
                     whole_wins=1,block_wins=1,any_wins=1,whole_lanes=1,block_lanes=3,whole_score=16,block_score=48,
                     whole_zero=0,block_zero=1,original_stored=1000,control_stored=950,whole_stored=800,block_stored=900,
                     best_stored=800,baseline=65536,ordinary_cold=57344,control_end=57344,whole_end=49152,
                     block_end=57344,best_end=49152,incumbent_end=57344,selected_end=49152,capability_before=6,
                     capability_control=6,capability_whole=8,capability_blocked=7,capability_best=8,exact=1)
        timing=dict(cold_ticks=2,mosaic_ticks=4,ticks_per_second=1000000)
        validate(summary,[group],timing)
        for key,value in (("whole_valid",0),("best",801),("block_lanes",65),("whole_zero",2)):
            with self.subTest(key=key),self.assertRaises(ValueError):validate(summary,[dict(group,**{key:value})],timing)
        for key,value in (("capability_best",7),("selected_end",57344),("members",4)):
            with self.subTest(key=key),self.assertRaises(ValueError):validate(dict(summary,**{key:value}),[group],timing)


if __name__=="__main__":unittest.main()
