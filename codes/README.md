# The tables of codes

What a car's fault codes mean is data, one file for each car, and the owner's to supply. The process reads the file that
`IVX_DIAGNOSTICS_CODES` names; without one it knows the standard codes alone (below), and of any other says the code itself and that nobody here knows its meaning.
`standin.json` is made up and for the stand-in car alone.

```json
{"form": 1, "car": "which car", "worn": {"PadWear": 85},
 "codes": {"X0202": {"title": "...", "words": "...", "advice": "...", "weight": "parked", "drive": "carefully", "part": "braking", "thing": "wheel", "place": "front left"}}}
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
| `part` | the system of the car that the code belongs to, one of `systems` in `systems.json`, for Nina's rules; see below. Left out: the standard code's, and for any other code `vehicle_system` |
| `thing`, `place` | the thing of the car, by the ontology's word, and where. Left out: none |

    bazel run //core:check-codes -- /path/to/table.json     # every line that would not be taken

An entry that is wrong is left out, with a line in the log; the others count.

## The standard codes

`standard.json` has every code that means the same in any car (P0, P2, P34 to P39, C0, B0, U0, U3): 9,532 of them. It lies under the car's own table, which goes
first; but a code that both have is never told as milder than here. It is made, not written:

    python3 codes/make.py OBDEX-CHECKOUT            # from groups.yaml, failures.yaml and OBDex's list (CC0-1.0) at the commit that make.py names
    python3 codes/make.py OBDEX-CHECKOUT --show     # which codes each group has

Its form is 2: a code has a title and a group, `"P0302": ["Cylinder 2 Misfire Detected", "misfire"]`, and the group has the rest: `words`, `advice`, `weight`,
`drive`, `part` (which system of the car) and `look_up` (what to search the web for; the code is put before it). `failures` says what the byte
after the dash means. **`groups.yaml` is what a person reads and mends**: our own words, for somebody who drives and repairs nothing. A group says `stop` only
where driving on is dangerous or destroys the car; a sensor of such a part is not the danger itself and says `carefully`; no group of the brakes, the
steering, the airbags, the high voltage or the oil says `on`.

`look_up` may stand in a car's own table too.

## The systems of the car

`systems.json` has the words that `part` may be. They are Nina's: her contract `car_faults` (`interfaces/car/car_faults.yaml` of nina-narratives)
names them, her rules reason over them, and this is a copy. `tests/systems_test.py` compares the two when `IVX_CAR_FAULTS` names that file, and says
that it did not when it does not. `make.py` takes no other word.

**A maker's pack, or a car's own table, names its parts in these words and no others**: `braking`, not "brakes" or the maker's name for a unit. An
entry with another word, or with a group, still counts with all that it says, "do not drive on" above all, but as of `vehicle_system`; the log says so
once for a table. `check-codes` names each such entry and fails: try a pack with it before it ships. A code of no system in the list is
`vehicle_system`, said or left out: never the nearest one. `vehicle_control` and `power_unit` are her groups of systems and stand for no code: a
fault of the brakes is `braking`, and her rules know what that belongs to.

A word in a title is not enough to put a standard code into a system: a body control module is no part of the engine. So `make.py` holds each range to
what it can be: a B code is `restraint`, `lamps`, `comfort_function`, `driver_assistance` or `vehicle_system`; a C code `braking`, `steering`, `wheels`, `lamps`,
`driver_assistance`, `transmission` or `vehicle_system`; a U code `vehicle_network`, but for two things. Where the computer of the brakes, the steering or
the restraints is not heard or sends invalid data, it is that system: that is what the person loses. And in U3 the circuits of the high voltage are
`traction_battery`, those of the hydrogen `fuel_supply`. Where a group has codes
of another range too, the table has it twice: `throttle`, and `throttle_U` with the same words.
