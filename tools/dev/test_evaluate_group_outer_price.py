"""Check inner/outer price closure and strictly larger-frame alternative refusal."""
import unittest
from evaluate_group_outer_price import validate_member,validate_arm


class OuterPrice(unittest.TestCase):
    def test_member_and_complete_price(self):
        row=dict(base=3,object=5,actual_method=2,inner_method=6,outer_method=1,actual_inner=500,
                 inner_bytes=300,outer_inner=700,actual_stored=200,inner_stored=180,control_stored=180,
                 outer_stored=170,exact=1)
        result=validate_member(row);self.assertEqual(result["extra_inner"],400)
        for field,value in (("control_stored",179),("outer_stored",181),("outer_inner",300),("outer_method",0)):
            with self.subTest(field=field),self.assertRaises(ValueError):validate_member(dict(row,**{field:value}))
        old=dict(arm="grouped",unit=4096,groups=1,members=1,packed=0,packed_members=0,selected_end=65536)
        prior=dict(summary=old,group_rows=[[3,1]])
        summary=dict(old | result,actual_end=65536,control_end=61440,outer_end=61440,exact=1,trials=6,groups_won=1)
        self.assertEqual(validate_arm(summary,[row],prior,["base","members"]),result)
        with self.assertRaises(ValueError):validate_arm(summary,[dict(row,base=4)],prior,["base","members"])


if __name__=="__main__":unittest.main()
