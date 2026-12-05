"""Compare identical numerical file sets across current-window discovery orders."""

import argparse
import hashlib
import json
from pathlib import Path
import re

from evaluate_advice_cadence import fields, require

MATRIX = (("stride8", 32), ("crossed", 64))
UNITS = (4096, 65536)
ORDERS = ("clustered", "spread")
POLICIES = ("default", "ordinal")
GRANT_FIELDS = ("ordinal_samples", "postings", "nominations", "peak_samples",
                "peak_grant", "peak_granted_bytes")


def read_profile(raw, cohort, families, unit, relation, order, policy, width=4, raw_mode=False):
    """Validate a complete actual compacted image and the frozen input scope."""
    lines = raw.decode("utf-8").splitlines()
    require(len(lines) == 2 and lines[0].startswith("numeric_scale ")
            and lines[1].startswith("numeric_scale_profile "), "missing exact scale receipt")
    header, result = map(fields, lines)
    digest = header.pop("input_digest")
    require(isinstance(digest, str) and re.fullmatch("[0-9a-f]{64}", digest), "invalid input digest")
    files = families*width if width else sum(2+family%4 for family in range(families))
    expected = dict(cohort=cohort, families=families, members_per_family=width,
                    unit=unit, capacity=512*1024*1024, related=int(relation == "related"), order=order,
                    policy=policy, files=files, logical_bytes=files*65536)
    if raw_mode:expected["encoding"]="raw"
    require(header == expected, "different frozen scale input scope")
    require(result["cpu_exact"] == result["retained_exact"] == 1 and result["idle_io"] == 0,
            "missing CPU/retained verification")
    require(all(isinstance(value, int) and value >= 0 for value in result.values()),
            "invalid scale provider or selection counter")
    require(all(result[k] > 0 and result[k] % unit == 0 for k in
                ("independent", "independent_head", "grouped", "grouped_head",
                 "ingested", "maintained")), "invalid protected geometry")
    require(result["bases"] <= result["members"] <= header["files"]
            and bool(result["bases"]) == bool(result["members"])
            and result["published"] <= result["attempted"], "invalid shared reference inventory")
    require(0 <= result["peak_samples"] <= result["peak_grant"] <= 128
            and bool(result["peak_grant"]) == bool(result["peak_granted_bytes"])
            and result["ordinal_samples"] <= result["sampled"], "invalid ordinal sample grant")
    if policy == "default":
        require(not any(result[k] for k in GRANT_FIELDS), "default admitted ordinal hints")
    return dict(sha256=hashlib.sha256(raw).hexdigest(), input_digest=digest, **result)


def compare(arms, relation="related"):
    """Keep independent controls fixed and separate order and policy effects."""
    require(set(arms) == {(o,p) for o in ORDERS for p in POLICIES}, "incomplete scale matrix")
    require(len({row["input_digest"] for row in arms.values()}) == 1, "input file set changed")
    savings = {}
    for order in ORDERS:
        default, ordinal = (arms[order, policy] for policy in POLICIES)
        require(all(default[k] == ordinal[k] for k in ("independent", "independent_head", "ingested")),
                "independent selected control changed")
        if relation=="unrelated":
            excluded={"sha256", *GRANT_FIELDS}
            require({k:v for k,v in default.items() if k not in excluded} ==
                    {k:v for k,v in ordinal.items() if k not in excluded}
                    and not ordinal["nominations"], "unrelated selected/provider control changed")
        whole = lambda row: row["grouped"]+row["grouped_head"]
        savings[order] = dict(policy_saving=whole(default)-whole(ordinal),
            default_group_saving=default["independent"]+default["independent_head"]-whole(default),
            ordinal_group_saving=ordinal["independent"]+ordinal["independent_head"]-whole(ordinal),
            members=ordinal["members"]-default["members"],
            bases=ordinal["bases"]-default["bases"],
            reads=ordinal["maintenance_reads"]-default["maintenance_reads"],
            calls=ordinal["maintenance_calls"]-default["maintenance_calls"],
            writes=ordinal["maintenance_writes"]-default["maintenance_writes"])
    return dict(by_order=savings,
                ordinal_group_saving_lost_to_spread=savings["clustered"]["ordinal_group_saving"]-
                savings["spread"]["ordinal_group_saving"],
                policy_saving_lost_to_spread=savings["clustered"]["policy_saving"]-
                savings["spread"]["policy_saving"])


def evaluate(logs):
    reports = []
    for cohort, families in MATRIX:
        for unit in UNITS:
            for relation in ("related", "unrelated"):
                arms = {}
                for order in ORDERS:
                    for policy in POLICIES:
                        name=f"{cohort}-{families}-{unit}-{relation}-{order}-{policy}.log"
                        arms[order, policy]=read_profile((logs/name).read_bytes(), cohort, families,
                                                        unit, relation, order, policy)
                delta=compare(arms,relation)
                reports.append(dict(cohort=cohort,families=families,unit=unit,relation=relation,
                    arms={order+"/"+policy:row for (order,policy),row in arms.items()},delta=delta))
    return dict(schema=1, reports=reports)


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("logs",type=Path)
    args=parser.parse_args()
    print(json.dumps(evaluate(args.logs),indent=2))


if __name__=="__main__":
    main()
