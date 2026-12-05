"""Regression checks for the fixed paired seal replay and causal policy fitting."""

from copy import deepcopy
from pathlib import Path
from tempfile import TemporaryDirectory
import unittest

from replay_seal_locality import Arm, PASS, allocation_unit, bind_json, offer_at, phases, positions


def arm(position="mirror"):
    """An admissible seal with one unit of savings after two completed turns."""
    price = {} if position == "mirror" else {
        "current_fully_packed": 4 * allocation_unit,
        "sealed_with_advice_fully_packed_bound": 3 * allocation_unit,
    }
    edits = [{"edited_member_mask": 3, "committed_input": 3119, "obsolete_bytes": allocation_unit}
             for _ in range(phases)]
    return Arm("a" * 64, {"file_bytes": 4 * allocation_unit},
               [{"file_bytes": 4 * allocation_unit} for _ in range(phases)], edits,
               price, {} if position == "mirror" else {"offered": int(position >= 2)},
               {"file_bytes": 4 * allocation_unit, "written_bytes": 0}, 0, ["b" * 64] * 4)


class ReplayPolicy(unittest.TestCase):
    def test_online_rule_does_not_read_future_observations(self):
        arms = {position: arm(position) for position in ("mirror", *positions)}
        policy = {"kind": "bounded", "minimum_reopens": 0, "minimum_units": 1,
                  "growth_weight": 1, "churn_weight": 0, "repeat_weight": 0}
        self.assertEqual(offer_at(arms, policy), 2)
        changed = deepcopy(arms)
        for sample in changed["mirror"].selected[2:]:
            sample["file_bytes"] *= 100
        for edit in changed["mirror"].edits[2:]:
            edit["obsolete_bytes"] *= 100
        self.assertEqual(offer_at(changed, policy), 2)

    def test_overlap_delays_only_locality_rule(self):
        arms = {position: arm(position) for position in ("mirror", *positions)}
        policy = {"kind": "bounded", "minimum_reopens": 2, "minimum_units": 1,
                  "growth_weight": 0, "churn_weight": 0, "repeat_weight": 1}
        self.assertEqual(offer_at(arms, policy), "mirror")
        arms["mirror"].edits[1]["edited_member_mask"] = 12
        self.assertEqual(offer_at(arms, policy), 2)
        policy["repeat_weight"] = 0
        self.assertEqual(offer_at(arms, policy), 2)

    def test_binding_cannot_change_on_resume(self):
        with TemporaryDirectory() as directory:
            path = Path(directory) / "frozen.json"
            bind_json(path, {"policy": 1})
            bind_json(path, {"policy": 1})
            with self.assertRaisesRegex(ValueError, "Existing binding differs"):
                bind_json(path, {"policy": 2})
            self.assertIn('"policy": 1', path.read_text())

    def test_exact_recovery_marker_and_cycles_required(self):
        lines = ["lifetime_baseline file_bytes=4"]
        for cycle in range(1, phases + 1):
            lines += [f"lifetime_cycle index={cycle}", f"edit_locality cycle={cycle}",
                      f"lifetime_selected cycle={cycle} file_bytes=4 sealed=0"]
        lines += [f"lifetime_provider cycles={phases} file_bytes=4",
                  "lifetime_edited_file_digest=" + ",".join(["b" * 64] * 4)]
        valid = ("\n".join(lines) + "\n").encode() + PASS
        with TemporaryDirectory() as directory:
            path = Path(directory) / "arm.log"
            path.write_bytes(valid)
            self.assertEqual(Arm.read(path, "mirror").charge, 4 * phases)
            path.write_bytes(valid.replace(b"cycle=2", b"cycle=1"))
            with self.assertRaises(ValueError):
                Arm.read(path, "mirror")
            path.write_bytes(valid[:-1])
            with self.assertRaises(ValueError):
                Arm.read(path, "mirror")


if __name__ == "__main__":
    unittest.main()
