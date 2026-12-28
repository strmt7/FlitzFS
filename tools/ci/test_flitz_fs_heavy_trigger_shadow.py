"""Original synthetic and immutable historical source replay; no live workflow."""

import json
import unittest
from copy import deepcopy

from tools.ci import flitz_fs_heavy_trigger_shadow as S

# Exact public immutable source identities, independently observed from the
# six consecutive one-path FS metadata commits; no historical event payload.
REPLAY = json.loads(r"""
[
  {
    "authority": "INDEPENDENT_IMMUTABLE_NATIVE_PARENT_DIFF",
    "before": "63e727ac595ee4e7b20da5170829c6538b7adf09",
    "after": "19dee8f5260b2bd0b047b5861612c5fb4fd8dd4a",
    "tree_before": "51996f91033ebd8d44257b3aba122eae8cbcd34f",
    "tree_after": "920ef448201da3b02d5999eb88111a55c2d12dfb",
    "parents": [
      "63e727ac595ee4e7b20da5170829c6538b7adf09"
    ],
    "complete": true,
    "changes": [
      {
        "path": ".github/workflows/flitz-clean-win32-link-stock-metadata.yml",
        "status": "modified",
        "old_mode": "100644",
        "new_mode": "100644",
        "old": {
          "bytes": 91200,
          "sha256": "683a598b06a473eaa59de92d7d2e4f5107d4aa9a128ed7e225ddb3caffb28cf9",
          "git1": "e2eae1fd607a8f6b8996e16972331f46e701855c",
          "git256": "d792022165dc22d2b130ab80adc61c58ca07bfaf0b22138a2db2a4130cf1b612"
        },
        "new": {
          "bytes": 91200,
          "sha256": "e30f4de8fc9ce4173839674d8cb5d2cf377c74cfc5b68918e481ab7250d9a83a",
          "git1": "8781a66768b0925e6db0094853f78ed6e4128232",
          "git256": "8ce81c643f0a0cb8f2890e0495941b6d2abfe6a396e06862dc14c3e1840904d0"
        }
      }
    ]
  },
  {
    "authority": "INDEPENDENT_IMMUTABLE_NATIVE_PARENT_DIFF",
    "before": "e3a311ca6284a3f062740b1485c2a70b10f14771",
    "after": "4e8f4db6a5173b0c0745de61c3ac47d62987a960",
    "tree_before": "e978736b8993b8e8e7d41ad6b73a5cd5336b2237",
    "tree_after": "7a49781782866c78d81e5a5013a6b7eef352bc64",
    "parents": [
      "e3a311ca6284a3f062740b1485c2a70b10f14771"
    ],
    "complete": true,
    "changes": [
      {
        "path": ".github/workflows/flitz-clean-win32-link-stock-metadata.yml",
        "status": "modified",
        "old_mode": "100644",
        "new_mode": "100644",
        "old": {
          "bytes": 62455,
          "sha256": "069cb0aa71e297b1e0a3193a3e82ccf93d4a13b357ac1334533bb607970a0ef8",
          "git1": "429f256f1bb571d51971e50df3c75fbb5c2e578f",
          "git256": "b9d081a28a8e1d868837cbab312dffd6b46c0f544a20784eb49f2de6ddea129c"
        },
        "new": {
          "bytes": 68440,
          "sha256": "2e1994c677e157e65c0e875def63aff2126fe74a455ac15373629c1844542a2c",
          "git1": "33f04f93b5ecb0529524dd7e4bd311705014dec1",
          "git256": "30d0df232793572cf27ce706671492eac0ac44aadb354d5c46e5f4bc18d69d26"
        }
      }
    ]
  },
  {
    "authority": "INDEPENDENT_IMMUTABLE_NATIVE_PARENT_DIFF",
    "before": "bb6684d711301cbb64dbda839e52d264ae57643b",
    "after": "622ae8b2a16ab9605559076af9ddb30546699c5f",
    "tree_before": "c946829468781165fc99e805757656e07d7e7ffb",
    "tree_after": "56f95eabf967160dcc9b2650dc53254d6a5568fa",
    "parents": [
      "bb6684d711301cbb64dbda839e52d264ae57643b"
    ],
    "complete": true,
    "changes": [
      {
        "path": ".github/workflows/flitz-clean-win32-link-stock-metadata.yml",
        "status": "modified",
        "old_mode": "100644",
        "new_mode": "100644",
        "old": {
          "bytes": 68440,
          "sha256": "68ac38ef777b547ab6b92cac29c44aa8cd183b072d94e31e7049a4dab6dfc9d3",
          "git1": "8e9a318f6e0c57ac529e0b672d083710af2384b1",
          "git256": "fceee810555d476f5a86d81c81748afaefb836ca8e2cdb53a65ca2a1422810e0"
        },
        "new": {
          "bytes": 88751,
          "sha256": "2111907c7406d7af49efb095bb84c682b6b32d0ca10eb8ca685292e124114b11",
          "git1": "d0dc0cf9098b1bfcb92fac97f7431ea0ba6d26e3",
          "git256": "cfd98ca41e0c7d3be9ba6caad21286e8a0fb55748c3c2f5af066990ff9d00ba1"
        }
      }
    ]
  },
  {
    "authority": "INDEPENDENT_IMMUTABLE_NATIVE_PARENT_DIFF",
    "before": "e6d417aa5b726ebf6f26c6febffdd3ccb0252a66",
    "after": "63e727ac595ee4e7b20da5170829c6538b7adf09",
    "tree_before": "945613daca95d4a05811104c96f5b8857899c9e4",
    "tree_after": "51996f91033ebd8d44257b3aba122eae8cbcd34f",
    "parents": [
      "e6d417aa5b726ebf6f26c6febffdd3ccb0252a66"
    ],
    "complete": true,
    "changes": [
      {
        "path": ".github/workflows/flitz-clean-win32-link-stock-metadata.yml",
        "status": "modified",
        "old_mode": "100644",
        "new_mode": "100644",
        "old": {
          "bytes": 88751,
          "sha256": "79ef270967ae71aafd03813a743034ae75cd3c8856e82c56cbd297184236d071",
          "git1": "d5ad7063574e57c4c2912043f50d41047d74ae67",
          "git256": "54eb06b537fde178f020f9a21935eaa167e832b777b3e920aca0c98541ef9aa2"
        },
        "new": {
          "bytes": 91200,
          "sha256": "683a598b06a473eaa59de92d7d2e4f5107d4aa9a128ed7e225ddb3caffb28cf9",
          "git1": "e2eae1fd607a8f6b8996e16972331f46e701855c",
          "git256": "d792022165dc22d2b130ab80adc61c58ca07bfaf0b22138a2db2a4130cf1b612"
        }
      }
    ]
  },
  {
    "authority": "INDEPENDENT_IMMUTABLE_NATIVE_PARENT_DIFF",
    "before": "4e8f4db6a5173b0c0745de61c3ac47d62987a960",
    "after": "bb6684d711301cbb64dbda839e52d264ae57643b",
    "tree_before": "7a49781782866c78d81e5a5013a6b7eef352bc64",
    "tree_after": "c946829468781165fc99e805757656e07d7e7ffb",
    "parents": [
      "4e8f4db6a5173b0c0745de61c3ac47d62987a960"
    ],
    "complete": true,
    "changes": [
      {
        "path": ".github/workflows/flitz-clean-win32-link-stock-metadata.yml",
        "status": "modified",
        "old_mode": "100644",
        "new_mode": "100644",
        "old": {
          "bytes": 68440,
          "sha256": "2e1994c677e157e65c0e875def63aff2126fe74a455ac15373629c1844542a2c",
          "git1": "33f04f93b5ecb0529524dd7e4bd311705014dec1",
          "git256": "30d0df232793572cf27ce706671492eac0ac44aadb354d5c46e5f4bc18d69d26"
        },
        "new": {
          "bytes": 68440,
          "sha256": "68ac38ef777b547ab6b92cac29c44aa8cd183b072d94e31e7049a4dab6dfc9d3",
          "git1": "8e9a318f6e0c57ac529e0b672d083710af2384b1",
          "git256": "fceee810555d476f5a86d81c81748afaefb836ca8e2cdb53a65ca2a1422810e0"
        }
      }
    ]
  },
  {
    "authority": "INDEPENDENT_IMMUTABLE_NATIVE_PARENT_DIFF",
    "before": "622ae8b2a16ab9605559076af9ddb30546699c5f",
    "after": "e6d417aa5b726ebf6f26c6febffdd3ccb0252a66",
    "tree_before": "56f95eabf967160dcc9b2650dc53254d6a5568fa",
    "tree_after": "945613daca95d4a05811104c96f5b8857899c9e4",
    "parents": [
      "622ae8b2a16ab9605559076af9ddb30546699c5f"
    ],
    "complete": true,
    "changes": [
      {
        "path": ".github/workflows/flitz-clean-win32-link-stock-metadata.yml",
        "status": "modified",
        "old_mode": "100644",
        "new_mode": "100644",
        "old": {
          "bytes": 88751,
          "sha256": "2111907c7406d7af49efb095bb84c682b6b32d0ca10eb8ca685292e124114b11",
          "git1": "d0dc0cf9098b1bfcb92fac97f7431ea0ba6d26e3",
          "git256": "cfd98ca41e0c7d3be9ba6caad21286e8a0fb55748c3c2f5af066990ff9d00ba1"
        },
        "new": {
          "bytes": 88751,
          "sha256": "79ef270967ae71aafd03813a743034ae75cd3c8856e82c56cbd297184236d071",
          "git1": "d5ad7063574e57c4c2912043f50d41047d74ae67",
          "git256": "54eb06b537fde178f020f9a21935eaa167e832b777b3e920aca0c98541ef9aa2"
        }
      }
    ]
  }
]
""")


def fixture():
    return deepcopy(REPLAY[0])


def event_for(diff, name="push"):
    return {
        "event_name": name,
        "repository": S.REPOSITORY,
        "ref": "refs/heads/main",
        "actor": "strmt7",
        "triggering_actor": "strmt7",
        "public": True,
        "private": False,
        "forced": False,
        "created": False,
        "deleted": False,
        "before": diff["before"],
        "after": diff["after"],
        "workflow_sha": diff["after"],
        "run_attempt": 1,
        "commit_count": 1,
    }


def run(diff=None, event=None, mode="HISTORICAL_REPLAY", pins=None):
    if diff is None:
        diff = fixture()
    if pins is None:
        pins = S.expected_workflow_pins()
    return S.classify_shadow(mode, diff, pins, event)


class HeavyTriggerShadowTests(unittest.TestCase):
    def assert_keep(self, out, reason):
        self.assertEqual(out["state"], "KEEP_ALL")
        self.assertEqual(out["reason"], reason)
        self.assertEqual(out["execution"], "KEEP_ALL")
        self.assertEqual(out["candidate_heavy"], [])
        self.assertEqual(out["skip_admission"], "NO")
        self.assertEqual(out["live_trigger_mutation"], "NO")
        self.assertEqual(out["protected"], list(S.PROTECTED))
        self.assertEqual(out["required_status"], "UNASSESSED")

    def assert_candidate(self, out, basis):
        self.assertEqual(out["state"], "CANDIDATE_ONLY")
        self.assertEqual(out["basis"], basis)
        self.assertEqual(out["reason"], "EXACT_EXCLUSIVE_METADATA_MODIFICATION")
        self.assertEqual(out["execution"], "KEEP_ALL")
        self.assertEqual(out["candidate_heavy"], list(S.HEAVY))
        self.assertEqual(out["protected"], list(S.PROTECTED))
        self.assertEqual(out["required_status"], "UNASSESSED")
        self.assertEqual(out["transitive_product_native_input_closure"], "UNASSESSED")
        self.assertEqual(out["actual_shadow_preflight"], "UNASSESSED")
        self.assertEqual(out["skip_admission"], "NO")
        self.assertEqual(out["live_trigger_mutation"], "NO")

    def test_exact_six_immutable_historical_replays(self):
        self.assertEqual(len(REPLAY), 6)
        self.assertEqual(len({x["after"] for x in REPLAY}), 6)
        for diff in REPLAY:
            self.assert_candidate(run(deepcopy(diff)), "IMMUTABLE_REPLAY")

    def test_hypothetical_live_shape_is_still_shadow(self):
        d = fixture()
        self.assert_candidate(run(d, event_for(d), "LIVE_SHADOW"), "LIVE_SHAPE_ONLY")
        self.assert_keep(run(d, event_for(d)), "REPLAY_EVENT_UNEXPECTED")

    def test_every_non_push_keeps_all(self):
        d = fixture()
        for name in (
            "workflow_dispatch",
            "schedule",
            "pull_request",
            "workflow_run",
            "release",
            "repository_dispatch",
            "merge_group",
            "unknown",
        ):
            self.assert_keep(run(d, event_for(d, name), "LIVE_SHADOW"), "NON_PUSH_KEEP")

    def test_mixed_or_empty_diff_never_candidate(self):
        base = fixture()
        d = deepcopy(base)
        d["changes"] = []
        self.assert_keep(run(d), "DIFF_NOT_EXCLUSIVE")
        for path in (
            "src/main.cpp",
            "include/flitzfs/fs.hpp",
            "tests/native_test.cpp",
            "CMakeLists.txt",
            "cmake/StageWindowsAsanRuntime.cmake",
            "tools/ci/prepare_hosted_tools.py",
            ".github/workflows/ci.yml",
            ".github/workflows/extent-reference.yml",
            ".github/workflows/security.yml",
            ".github/workflows/flitz-clean-win32-link-only.yml",
            "tools/ci/flitz_clean_win32_link_only.ps1",
            ".github/workflows/clang-fs-l0-configuration.yml",
            ".github/workflows/clang-known-calibration.yml",
            "tools/ci/clang_public_push_route_policy.json",
            "LICENSING.md",
            ".gitattributes",
            "README.md",
            "unknown.bin",
        ):
            d = deepcopy(base)
            row = deepcopy(d["changes"][0])
            row["path"] = path
            d["changes"].append(row)
            self.assert_keep(run(d), "DIFF_NOT_EXCLUSIVE")

    def test_exact_single_path_only(self):
        for path in (
            "src/main.cpp",
            ".github/workflows/ci.yml",
            ".github/workflows/extent-reference.yml",
            ".github/workflows/flitz-clean-win32-link-stock-metadata.yaml",
            ".github/workflows/FLITZ-CLEAN-WIN32-LINK-STOCK-METADATA.yml",
            "./" + S.EXACT_METADATA,
            S.EXACT_METADATA + "/",
            "tools/ci/flitz-clean-win32-link-stock-metadata.yml",
            "SECURITY.md",
            ".github/workflows/flitz-clean-win32-link-only.yml",
            "tools/ci/flitz_clean_win32_link_only.ps1",
            ".github/workflows/clang-fs-l0-configuration.yml",
            ".github/workflows/clang-known-calibration.yml",
            "README.md",
            "CMakeLists.txt",
            "unknown.bin",
        ):
            d = fixture()
            d["changes"][0]["path"] = path
            out = run(d)
            self.assert_keep(out, "CHANGE_NOT_FIXED_METADATA")
            self.assertNotIn(path, repr(out))

    def test_status_mode_and_identity_keep_all(self):
        for status in ("added", "removed", "renamed", "copied", "changed", None):
            d = fixture()
            d["changes"][0]["status"] = status
            self.assert_keep(run(d), "CHANGE_STATUS")
        for key in ("old_mode", "new_mode"):
            for mode in ("100755", "120000", "160000", 100644, None):
                d = fixture()
                d["changes"][0][key] = mode
                self.assert_keep(run(d), "CHANGE_MODE")
        d = fixture()
        d["changes"][0]["new"] = deepcopy(d["changes"][0]["old"])
        self.assert_keep(run(d), "CHANGE_IDENTITY")

    def test_unavailable_incomplete_or_ambiguous_diff(self):
        for key, value, reason in (
            ("authority", "PATH_TRIGGER_INCLUSION", "DIFF_AUTHORITY"),
            ("complete", False, "DIFF_INCOMPLETE"),
            ("complete", 1, "DIFF_INCOMPLETE"),
            ("before", "0" * 40, "DIFF_BEFORE"),
            ("after", "bad", "DIFF_AFTER"),
            ("tree_before", "0" * 40, "DIFF_TREE"),
            ("parents", [], "DIFF_PARENT"),
            ("parents", ["1" * 40, "2" * 40], "DIFF_PARENT"),
            ("parents", ["2" * 40], "DIFF_PARENT"),
            ("changes", [None] * (S.DIFF_CAP + 1), "DIFF_BOUND"),
        ):
            d = fixture()
            d[key] = value
            self.assert_keep(run(d), reason)
        d = fixture()
        d["tree_after"] = d["tree_before"]
        self.assert_keep(run(d), "DIFF_IDENTITY")

    def test_live_normal_owner_event_shape_only(self):
        base = fixture()
        for key, value, reason in (
            ("repository", "owner/other", "EVENT_REPOSITORY"),
            ("ref", "refs/heads/other", "EVENT_REF"),
            ("actor", "dependabot[bot]", "EVENT_ACTOR"),
            ("triggering_actor", "other", "EVENT_ACTOR"),
            ("public", False, "EVENT_VISIBILITY"),
            ("private", True, "EVENT_VISIBILITY"),
            ("forced", True, "EVENT_NOT_NORMAL"),
            ("created", True, "EVENT_NOT_NORMAL"),
            ("deleted", True, "EVENT_NOT_NORMAL"),
            ("forced", 0, "EVENT_NOT_NORMAL"),
            ("before", "1" * 40, "EVENT_DIFF"),
            ("after", "2" * 40, "EVENT_DIFF"),
            ("workflow_sha", "3" * 40, "EVENT_WORKFLOW"),
            ("run_attempt", 2, "EVENT_ATTEMPT"),
            ("run_attempt", True, "EVENT_ATTEMPT"),
            ("commit_count", 2, "EVENT_COMMIT_COUNT"),
        ):
            e = event_for(base)
            e[key] = value
            self.assert_keep(run(base, e, "LIVE_SHADOW"), reason)
        e = event_for(base)
        del e["forced"]
        self.assert_keep(run(base, e, "LIVE_SHADOW"), "EVENT_FIELDS")

    def test_workflow_pin_drift_always_keeps_all(self):
        d = fixture()
        rows = S.expected_workflow_pins()
        for path in tuple(rows):
            p = deepcopy(rows)
            del p[path]
            self.assert_keep(run(d, pins=p), "WORKFLOW_ROSTER")
            for key, value in (("bytes", 1), ("sha256", "a" * 64), ("git1", "b" * 40), ("git256", "c" * 64)):
                p = deepcopy(rows)
                p[path][key] = value
                self.assert_keep(run(d, pins=p), "WORKFLOW_PIN")
        p = deepcopy(rows)
        p["extra"] = next(iter(rows.values()))
        self.assert_keep(run(d, pins=p), "WORKFLOW_ROSTER")
        self.assertEqual(S.expected_workflow_pins(), rows)

    def test_closed_primitive_types_no_custom_compare(self):
        class Tripwire:
            def __hash__(self):
                return hash("authority")

            def __eq__(self, _):
                raise AssertionError("custom equality executed")

            def __len__(self):
                raise AssertionError("custom length executed")

            def __str__(self):
                raise AssertionError("custom conversion executed")

        self.assert_keep(run({Tripwire(): 1}), "DIFF_FIELDS")
        d = fixture()
        d["changes"][0]["path"] = Tripwire()
        self.assert_keep(run(d), "CHANGE_NOT_FIXED_METADATA")
        d = fixture()
        d["changes"][0]["old"] = {Tripwire(): 1}
        self.assert_keep(run(d), "CHANGE_PIN")
        d = fixture()
        self.assert_keep(run(d, {Tripwire(): 1}, "LIVE_SHADOW"), "EVENT_FIELDS")
        self.assert_keep(run(d, mode=Tripwire()), "SHADOW_MODE")

    def test_bad_metadata_pin_or_row_keeps_all(self):
        for key, value in (
            ("bytes", True),
            ("bytes", 0),
            ("bytes", S.PIN_CAP + 1),
            ("sha256", "not-a-pin"),
            ("git1", "0" * 40),
            ("git256", "x" * 64),
        ):
            d = fixture()
            d["changes"][0]["old"][key] = value
            self.assert_keep(run(d), "CHANGE_PIN")
        d = fixture()
        d["changes"][0]["extra"] = "private-path"
        out = run(d)
        self.assert_keep(out, "CHANGE_FIELDS")
        self.assertNotIn("private-path", repr(out))

    def test_result_cannot_mutate_internal_protected_roster(self):
        d = fixture()
        out = run(d)
        out["protected"].clear()
        out["candidate_heavy"].clear()
        self.assert_candidate(run(d), "IMMUTABLE_REPLAY")


if __name__ == "__main__":
    unittest.main()
