# The tables of codes

What a car's fault codes mean is data, one file for each car, and the owner's to supply. The process reads the file that
`IVX_DIAGNOSTICS_CODES` names; without one it knows no code, says the code itself and that nobody here knows its meaning.
`standin.json` is made up and for the stand-in car alone.

```json
{"form": 1, "car": "which car", "worn": {"PadWear": 85},
 "codes": {"X0202": {"title": "...", "words": "...", "advice": "...", "weight": "parked", "drive": "carefully", "thing": "wheel", "place": "front left"}}}
```

| | |
|---|---|
| `worn` | from how many percent on a part is told as worn: `PadWear`, `ClutchWear`, `WiperWear`. Left out: the car's number is not judged |
| the code | as the control unit has it, up to 15 letters. `X0202` counts for `X0202-13` as well, if that has no entry of its own |
| `title` | must be there: plain words, up to 79 bytes |
| `words`, `advice` | what it means, up to 399 bytes; what to do, up to 239 |
| `weight` | `now`: tell at once; `parked`: tell when the car stands; `note`: worth knowing. Left out: not known |
| `drive` | `on`, `carefully`, or `stop`: do not drive on. Left out: not known, and it is said so, never taken for a yes |
| `manual` | what to look for in the car's manual, in a manual's words: a warning light by its name and look ("ABS light, yellow"). Up to 199 bytes. Left out: the title |
| `thing`, `place` | the thing of the car, by the ontology's word, and where. Left out: none |

    bazel run //core:check-codes -- /path/to/table.json     # every line that would not be taken

An entry that is wrong is left out, with a line in the log; the others count.

## The standard codes

`standard.json` has every code that means the same in any car (P0, P2, P34 to P39, C0, B0, U0, U3): 9,532 of them. It lies under the car's own table, which goes
first; but a code that both have is never told as milder than here. It is made, not written:

    python3 codes/make.py OBDEX-CHECKOUT            # from groups.yaml, failures.yaml and OBDex's list (CC0-1.0) at the commit that make.py names
    python3 codes/make.py OBDEX-CHECKOUT --show     # which codes each group has

Its form is 2: a code has a title and a group, `"P0302": ["Cylinder 2 Misfire Detected", "misfire"]`, and the group has the rest: `words`, `advice`, `weight`,
`drive`, `part` (which part of the car, for Nina's rules) and `look_up` (what to search the web for; the code is put before it). `failures` says what the byte
after the dash means. **`groups.yaml` is what a person reads and mends**: our own words, for somebody who drives and repairs nothing. A group says `stop` only
where driving on is dangerous or destroys the car; a sensor of such a part is not the danger itself and says `carefully`; no group of the brakes, the
steering, the airbags, the high voltage or the oil says `on`.

`part` and `look_up` may stand in a car's own table too.
