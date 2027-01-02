#!/usr/bin/env python3
"""The table of the standard codes (standard.json) from groups.yaml, failures.yaml and OBDex's list of codes and titles.

    make.py OBDEX-CHECKOUT        write standard.json
    make.py OBDEX-CHECKOUT --show [GROUP]   what goes where: some of each group, or all of one

OBDex: https://github.com/foerbsnavi/OBDex, data CC0-1.0, at the commit named below. Its codes and titles only."""
import glob, json, os, re, subprocess, sys
import yaml

AT = "143c98abd01df1710f9b55767ae9f1c4079f0a4b"
HERE = os.path.dirname(os.path.abspath(__file__))
TITLE, WORDS, ADVICE, LOOK_UP = 79, 399, 239, 119  # the model's messages (system/diagnostics/package.art)
PARTS = json.load(open(os.path.join(HERE, "systems.json")))["systems"]  # the car's systems in the words of Nina's contract, without its groups
# A word of its title does not put a code into the engine: its first letters say what it may belong to, and what else it is called is the last word
# here. P: what its group says. The codes of U3 about the high voltage and the hydrogen are of those things, and no talk between computers.
BY_RANGE = {"B": ({"restraint", "lamps", "comfort_function", "driver_assistance"}, "vehicle_system"),
            "C": ({"braking", "steering", "wheels", "lamps", "driver_assistance", "transmission"}, "vehicle_system"),
            "U0": ({"braking", "steering", "restraint"}, "vehicle_network"), "U3": ({"traction_battery", "fuel_supply"}, "vehicle_network")}
# And of U0 only where a computer is not heard or not understood: what it looks after is what the person loses.
LOST = re.compile(r"Lost Co|Invalid Data")
NEVER_ON = {"braking", "steering", "restraint", "traction_battery", "lubrication"}
SHORTER = [("Control Circuit Driver Current/Temperature Too High", "Driver Too Hot or Current Too High"), ("Hybrid/EV ", ""), (" Communication With", " Contact With"),
           ("Range/Performance", "Performance"), ("Intermittent/Erratic", "Intermittent"), ("Control Module", "Module"), ("Temperature", "Temp"), ("Insufficient", "Too Little"), ("Electric/Auxiliary", "Auxiliary"), ("Turbocharger/Supercharger", "Turbo"), ("Manifold Absolute Pressure", "Manifold Pressure"),
           (" - Single Sensor or Center", " - Center"), ("Cold Start Fuel", "Cold Start:"), (" Circuit", "")]


def groups():
    out = yaml.safe_load(open(os.path.join(HERE, "groups.yaml")))["groups"]
    for g in out:
        g["at"] = re.compile(r"(?<![a-z])(?:" + g["match"] + ")", re.I)
    return out


def codes(obdex):
    at = subprocess.run(["git", "-C", obdex, "rev-parse", "HEAD"], capture_output=True, text=True).stdout.strip()
    if at != AT:
        sys.exit(f"OBDex is at {at or 'no commit'}, not at {AT}")
    out = {}
    for path in sorted(glob.glob(os.path.join(obdex, "data/generic/*.yaml"))):
        for one in yaml.load(open(path), getattr(yaml, "CSafeLoader", yaml.SafeLoader)):
            if "No Defined Meaning" in one["title"]["en"]:
                continue
            title = one["title"]["en"].split(" - Duplicate Listing")[0]
            out[one["code"]] = " ".join(title.replace('"', "").split())
    return out


def short(title):
    for a, b in SHORTER:
        if len(title.encode()) <= TITLE:
            break
        title = title.replace(a, b)
    return title


def of(all_groups, code, title):
    return next(g for g in all_groups if code[0] in g.get("family", code[0]) and g["at"].search(title))


def system(code, title, part):
    """The system of a code whose group says `part`."""
    for first, (may, other) in BY_RANGE.items():
        if code.startswith(first):
            return part if part in may and (first != "U0" or LOST.match(title)) else other
    return part


def made(all_groups, listed):
    """The groups and the codes of the table. A group whose part is not for the code's range is there twice, the second time with what is."""
    table, codes = {}, {}
    for code, title in sorted(listed.items()):
        g = of(all_groups, code, title)
        part = system(code, title, g["part"])
        name = g["id"] if part == g["part"] else f"{g['id']}_{code[0]}"
        table[name] = {"part": part, **{k: g[k] for k in ("weight", "drive", "words", "advice", "look_up")}}
        codes[code] = [short(title), name]
    order = [n for g in all_groups for n in (g["id"], *(f"{g['id']}_{letter}" for letter in "BCU")) if n in table]
    return {n: table[n] for n in order}, codes


def wrong(table):
    """What a table may not be, by its own words; also the test's (tests/systems_test.py)."""
    bad = []
    for name, g in table["groups"].items():
        if g["part"] not in PARTS: bad.append(f"{name}: no system of systems.json: {g['part']}")
        if (g["part"] in NEVER_ON or name.startswith("lost_")) and g["drive"] == "on": bad.append(f"{name}: drive on, and it is {g['part']}")
        if g["drive"] == "stop" and g["weight"] != "now": bad.append(f"{name}: stop, and not told at once")
        for key, most in ("words", WORDS), ("advice", ADVICE), ("look_up", LOOK_UP):
            if not g[key] or len(g[key].encode()) > most: bad.append(f"{name}: {key} is empty or longer than {most}")
    for code, (title, group) in table["codes"].items():
        if not re.fullmatch(r"(P0|P2|P3[4-9]|C0|B0|U0|U3)[0-9A-F]{2,3}", code): bad.append(f"{code}: not a standard code")
        if not title or len(title.encode()) > TITLE: bad.append(f"{code}: its title is longer than {TITLE}: {title}")
        if group not in table["groups"]: bad.append(f"{code}: no such group: {group}")
        elif system(code, title, table["groups"][group]["part"]) != table["groups"][group]["part"]: bad.append(f"{code}: not for its range: {table['groups'][group]['part']}")
    return bad


def main():
    all_groups, listed = groups(), codes(sys.argv[1])
    used, its_codes = made(all_groups, listed)
    table = {"form": 2, "car": "any car: the standard codes", "source": f"codes and titles: OBDex {AT[:12]}, CC0-1.0", "groups": used,
             "failures": yaml.safe_load(open(os.path.join(HERE, "failures.yaml"))), "codes": its_codes}
    if "--show" in sys.argv:
        one = (sys.argv[sys.argv.index("--show") + 1:] or [None])[0]
        for name, g in used.items():
            its = [f"{c} {t}" for c, (t, i) in table["codes"].items() if i == name]
            if one in (None, name):
                print(f"{name} ({len(its)}, {g['part']}, {g['drive']}):", *(its if one else its[:: max(1, len(its) // 6)][:6]), sep="\n    ")
        return
    bad = wrong(table) + [f"{g['id']}: no code is in it and has its part" for g in all_groups if g["id"] not in used]
    if bad:
        sys.exit("\n".join(bad))
    with open(os.path.join(HERE, "standard.json"), "w") as out:
        out.write('{\n' + ",\n".join(f' {json.dumps(k)}: ' + (json.dumps(v, ensure_ascii=False) if not isinstance(v, dict) else
                  "{\n" + ",\n".join(f"  {json.dumps(a)}: {json.dumps(b, ensure_ascii=False)}" for a, b in v.items()) + "\n }") for k, v in table.items()) + "\n}\n")
    print(len(table["codes"]), "codes in", len(table["groups"]), "groups")


if __name__ == "__main__":
    main()
