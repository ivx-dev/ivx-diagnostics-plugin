# The table of codes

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
