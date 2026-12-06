"""Check exact prior membership, competing member prices and root authority."""
import unittest
from evaluate_group_settled_cold import validate_arm


class SettledCold(unittest.TestCase):
    def test_competition(self):
        prior=dict(arm="grouped",unit=4096,bases=1,packed=0,members=2,packed_members=0,trials=2,wins=2,
                   baseline=65536,actual=57344,capability_before=4,capability_after=8,stored_saved=300)
        summary=dict(prior,foreground_wins=2,prefix_foreground=57344,capability_fixed=8,capability_competing=8,
                     exact=1,kept=1,tied=0,lost=1,baseline_stored=600,prefix_stored=590,chosen_stored=510,
                     ordinary_before=1000,ordinary_after=600,ordinary_cold=49152,fixed_cold=49152,
                     competing_cold=40960,selected_cold=40960)
        rows=[dict(object=1,foreground=600,ordinary_cold=400,prefix_foreground=450,prefix_cold=310,competing=310,exact=1),
              dict(object=2,foreground=500,ordinary_cold=200,prefix_foreground=350,prefix_cold=280,competing=200,exact=1)]
        time=dict(ordinary_ticks=5,prefix_ticks=2,competing_ticks=1,ticks_per_second=1000000)
        validate_arm(summary,rows,prior,time)
        for key,value in (("chosen_stored",509),("members",3),("capability_competing",4),("selected_cold",49152)):
            with self.subTest(key=key),self.assertRaises(ValueError):
                validate_arm(dict(summary,**{key:value}),rows,prior,time)
        with self.assertRaises(ValueError):
            validate_arm(summary,[dict(rows[0],competing=400),rows[1]],prior,time)


if __name__=="__main__":unittest.main()
