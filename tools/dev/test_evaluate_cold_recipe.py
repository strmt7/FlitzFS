"""Check exact portfolio-replay accounting and frozen selected counts."""

import unittest

from evaluate_cold_recipe import compare_stage, frozen_stage_references


class ColdRecipe(unittest.TestCase):
    def test_ready_exact(self):
        old = dict(ready=1, published=1, cold_trials=17, cold_reused=2, target_writes=512)
        new = dict(old, cold_trials=13, cold_recipe_attempts=4, cold_recipe_reused=4)
        self.assertEqual(compare_stage(old,new,4),dict(full_before=17,full_after=13,
                          recipe_attempts=4,recipe_reused=4))
        for key,value in (("target_writes",513),("cold_recipe_attempts",5),
                          ("cold_recipe_reused",3),("cold_trials",14),("cold_reused",3)):
            with self.subTest(key=key), self.assertRaises(ValueError):
                compare_stage(old,dict(new,**{key:value}),4)

    def test_decline_receipt(self):
        old = dict(ready=0, published=0, target_writes=0)
        self.assertEqual(compare_stage(old,old,0)["recipe_reused"],0)
        with self.assertRaises(ValueError):
            compare_stage(old,dict(old,cold_recipe_reused=1),0)

    def test_frozen_selected_winning_counts(self):
        previous, wins, _ = frozen_stage_references()
        actual = {group:sum(wins[(name,a["arm"])] for name,arms in profiles.items()
                            for a in arms if a["ready"]) for group,profiles in previous.items()}
        self.assertEqual(actual,dict(large=470,small=146))


if __name__ == "__main__":
    unittest.main()
