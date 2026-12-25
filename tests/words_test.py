"""No sentence of the plugin reassures anybody: that all is well, or that one may drive, is never its word (the manual's plugin
has the same test).

    words_test.py FILE...    every text between double quotes in these files is read
"""
import re
import sys

NEVER = re.compile(r"\b(safe(ly)? to|(?<!where it )is safe|(can|may) (still |safely )?(drive|go) on|keep driving|nothing( is|'s)? wrong|(?<!reported )no faults?|"
                   r"no problem|harmless|all('s| is)? (well|right|fine|good)|don't worry|do not worry|no need to)\b", re.I)


def wrong(text):
    return [s for s in re.findall(r'"((?:[^"\\\n]|\\.)*)"', text) if NEVER.search(s)]


for bad in ("You can drive on", "Nothing is wrong", "It is safe to drive", "The car has no fault", "The car reports no fault"):
    assert wrong(f'"{bad}"'), bad
assert not wrong('"The car has reported no fault to me." "Stop where it is safe and do not drive on."')
found = [(name, s) for name in sys.argv[1:] for s in wrong(open(name, encoding="utf-8").read())]
assert len(sys.argv) > 6, "too few files"
sys.exit("\n".join(f"{n}: {s}" for n, s in found) if found else print(f"PASS {len(sys.argv) - 1} files, no reassurance") or 0)
