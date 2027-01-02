"""The systems of the car that a fault can belong to (codes/systems.json) are those of Nina's contract, and the tables of codes use
no other word.

    systems_test.py             codes/ alone
    IVX_CAR_FAULTS=/a/checkout/of/nina-narratives/interfaces/car/car_faults.yaml systems_test.py      and the copy beside the contract
"""
import copy
import importlib.util
import json
import os
import re
import sys

import yaml

codes = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "codes")
spec = importlib.util.spec_from_file_location("make", os.path.join(codes, "make.py"))
make = importlib.util.module_from_spec(spec)
spec.loader.exec_module(make)


def read(name):
    return json.load(open(os.path.join(codes, name), encoding="utf-8"))


def differ(ours, contract):
    """Where the copy is not what the contract says."""
    port = contract["ports"]["fault_report"]
    told_for_none = [m[1] for line in contract["contract"] if (m := re.search(r"\bA group \(([^)]*)\) is told for no code", line))]
    return [what for what, is_so in (
        ("it is another contract", contract["family"] == "car_faults" and contract["version"] == 1),
        (f"its family is {port['family']}", sorted(port["family"]) == sorted(ours["systems"] + ours["groups"])),
        (f"its unknown is {port['unknown']}", port["unknown"] == ours["unknown"]),
        (f"its groups are {told_for_none}", [sorted(one.split(", ")) for one in told_for_none] == [sorted(ours["groups"])])) if not is_so]


systems, table = read("systems.json"), read("standard.json")
assert systems["unknown"] in systems["systems"] and not set(systems["groups"]) & set(systems["systems"])
assert all(len(one) < 24 for one in systems["systems"]), "longer than the message carries"

assert not make.wrong(table), make.wrong(table)
for bad in ("brakes", "", *systems["groups"]):  # a word of before, none, and a group of systems
    planted = copy.deepcopy(table)
    planted["groups"]["misfire"]["part"] = bad
    assert make.wrong(planted) == [f"misfire: no system of systems.json: {bad}"], (bad, make.wrong(planted))
groups = {g["id"]: g for g in make.groups()}
for name, g in table["groups"].items():
    of = groups.get(name) or groups[name[:-2]]  # throttle_U: the words of throttle, and the system that a U code has
    assert all(g[k] == of[k] for k in ("words", "advice", "weight", "drive", "look_up")) and (name not in groups or g["part"] == of["part"]), f"{name}: standard.json is not made from groups.yaml: codes/make.py"
planted = copy.deepcopy(table)
planted["groups"]["other_body"]["part"] = "engine"  # a word of its title makes no body code one of the engine
assert len(make.wrong(planted)) == sum(g == "other_body" for _, g in table["codes"].values()) > 0
assert all(one["part"] in systems["systems"] for one in read("standin.json")["codes"].values())
print("PASS the tables name systems of the contract's, never a group and no other word")

path = os.environ.get("IVX_CAR_FAULTS")
if not path:
    sys.exit(print("SKIP the copy beside the contract: IVX_CAR_FAULTS is not set (car_faults.yaml is in nina-narratives, another repository)"))
contract = yaml.safe_load(open(path, encoding="utf-8"))
assert not differ(systems, contract), f"codes/systems.json is not the contract's: {'; '.join(differ(systems, contract))}"
for planted in (lambda c: c["ports"]["fault_report"]["family"].append("wings"), lambda c: c["ports"]["fault_report"].update(unknown="engine"),
                lambda c: c.update(contract=[line.replace("(vehicle_control, power_unit)", "(vehicle_control)") for line in c["contract"]])):
    other = copy.deepcopy(contract)
    planted(other)
    assert len(differ(systems, other)) == 1, differ(systems, other)
print("PASS the copy is what the contract says")
