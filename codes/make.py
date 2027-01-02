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
    return next(g for g in all_groups if code.startswith(g.get("family", "")) and g["at"].search(title))


def wrong(table):
    """What a table may not be, by its own words; also the test's (tests/systems_test.py)."""
    bad = []
    for name, g in table["groups"].items():
        if g["part"] not in PARTS: bad.append(f"{name}: no system of systems.json: {g['part']}")
        if g["part"] in NEVER_ON and g["drive"] == "on": bad.append(f"{name}: drive on, and it is {g['part']}")
        if g["drive"] == "stop" and g["weight"] != "now": bad.append(f"{name}: stop, and not told at once")
        for key, most in ("words", WORDS), ("advice", ADVICE), ("look_up", LOOK_UP):
            if not g[key] or len(g[key].encode()) > most: bad.append(f"{name}: {key} is empty or longer than {most}")
    for code, (title, group) in table["codes"].items():
        if not re.fullmatch(r"(P0|P2|P3[4-9]|C0|B0|U0|U3)[0-9A-F]{2,3}", code): bad.append(f"{code}: not a standard code")
        if not title or len(title.encode()) > TITLE: bad.append(f"{code}: its title is longer than {TITLE}: {title}")
        if group not in table["groups"]: bad.append(f"{code}: no such group: {group}")
    return bad


def main():
    all_groups, listed = groups(), codes(sys.argv[1])
    table = {"form": 2, "car": "any car: the standard codes", "source": f"codes and titles: OBDex {AT[:12]}, CC0-1.0", "groups": {
        g["id"]: {k: g[k] for k in ("part", "weight", "drive", "words", "advice", "look_up")} for g in all_groups},
        "failures": yaml.safe_load(open(os.path.join(HERE, "failures.yaml"))),
        "codes": {c: [short(t), of(all_groups, c, t)["id"]] for c, t in sorted(listed.items())}}
    if "--show" in sys.argv:
        one = (sys.argv[sys.argv.index("--show") + 1:] or [None])[0]
        for g in all_groups:
            its = [f"{c} {t}" for c, (t, i) in table["codes"].items() if i == g["id"]]
            if one in (None, g["id"]):
                print(f"{g['id']} ({len(its)}, {g['drive']}):", *(its if one else its[:: max(1, len(its) // 6)][:6]), sep="\n    ")
        return
    unused = set(table["groups"]) - {g for _, g in table["codes"].values()}
    bad = wrong(table) + [f"{g}: no code is in it" for g in unused]
    if bad:
        sys.exit("\n".join(bad))
    with open(os.path.join(HERE, "standard.json"), "w") as out:
        out.write('{\n' + ",\n".join(f' {json.dumps(k)}: ' + (json.dumps(v, ensure_ascii=False) if not isinstance(v, dict) else
                  "{\n" + ",\n".join(f"  {json.dumps(a)}: {json.dumps(b, ensure_ascii=False)}" for a, b in v.items()) + "\n }") for k, v in table.items()) + "\n}\n")
    print(len(table["codes"]), "codes in", len(table["groups"]), "groups")


if __name__ == "__main__":
    main()
