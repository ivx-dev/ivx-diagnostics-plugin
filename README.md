# The Onboard Debugger

What the car says is wrong with it, in plain words, what to do about it, and what was wrong before: on a card, in the
opened view, and by Nina's three tools. It reads and tells. It clears no fault, resets nothing, sets nothing in the
vehicle, does not read the car's number, and sends nothing out of the car.

Apache-2.0. The codes and their titles in `codes/standard.json` come from [OBDex](https://github.com/foerbsnavi/OBDex) (data CC0-1.0); what is said of them is ours.
A car's or a maker's own table, and a real car's faults, do not belong in this repository.
Definition: IVX-VEH-002 5.11, work on s-a5ed9b30.

| | |
|---|---|
| `system/diagnostics/` | the model: state, `Now`, `Explain`, `History`, which read, and `Open`, which one the view shows |
| `system/diagnostic_source/` | the port to whoever reads faults, instance 0 the car's units, 1 our own unit. A proposal to Theia, which has no such service yet; until then `standin/` answers, and in a car nobody (ivx's ledger gives out instance 0 alone). Who does not answer is asked ever more rarely, up to every 30 s (`core/Asker.h`) |
| `core/` | what it thinks, in plain C++: the table of codes, the car's signals and what they mean, the picture of all sources, the history |
| `codes/` | the standard codes, the forms of a table of codes, a made-up table for the stand-in, and the systems of the car (`systems.json`) |
| `apps/*/impl/`, `qml/` | the process and the view. `apps/*/lib`, `apps/*/main`, `proto/`, `config/`, `standin/lib` are generated |
| `nina/` | her tools and her prompt |
| `proto/system/car_manual/` | the manual's messages, a copy of ivx-manual-plugin's. `tools/rig test` fetches those at its head and fails when they differ |

What it holds to:

- Not there, no link, still asking and "asked, and no fault" are four things, and none of them is told as good: an empty
  list is "the car has reported no fault to me", with whoever was not heard (`say`), and where to look up what a person
  notices (`look_also`). `tests/words_test.py` keeps every sentence of ours from reassuring anybody.
- A source that falls silent ends nothing: its fault stays as "last heard", and the car is not called well.
- A code that the table does not have is shown as the code and "not in this car's table". Whether to drive on is then
  not known, and never a yes.
- What the manual says is asked of the car's manual (plugin 24) when a person wants it, and shown as it is written there, with its
  page. A passage that fits only weakly is told as none; no manual, one that cannot be read, and no answer are three things.
- The opened view has two faces: in a third of the screen the worst fault and what to do (`Simple.qml`), from two thirds on the list,
  the one that is open and what was before (`Full.qml`). Which one is open is in the state (`Open`), and in neither face.
- To somebody who noticed something a caution comes first, whatever the list says: it is in every answer
  (`say_first_if_something_was_noticed`), so that it is not left to her model.
- Each fault in the state names the system of the car that it belongs to (`part`), in the words of Nina's contract, so that her rules can reason
  over systems and never over codes. Where nobody can say which, it is `vehicle_system`. The view shows no such word.
- What our own unit has is kept apart and never called the car's.
- What a stand-in or a simulated vehicle says is said to be made up.

| Environment | |
|---|---|
| `IVX_DIAGNOSTICS_CODES` | the car's own table; none: only the standard codes can be explained |
| `IVX_DIAGNOSTICS_STANDARD` | a table of the standard codes in place of the installed one. None: `standard.json` beside the process, where `CMakeLists.txt` installs it; not there either: only the car's own |
| `IVX_VEHICLE_BROKER`, `_CA`, `_NAME`, `_TOKEN` | the Databroker, with a token that reads the paths of `core/Signals.cpp` and nothing else (ivx-hmi `vehicle/README.md`) |
| `IVX_VEHICLE_KIND` | `vehicle` in a car; anything else: its signals are a simulated car's |

## Building and testing

The commit of ivx-hmi in `MODULE.bazel` is what it is built with; `bazel build //...` (9.1.0) here needs nothing beside it.
What needs all processes runs inside a checkout of ivx-hmi:

    IVX_HMI=/a/checkout/that/cannot/push tools/rig test       # the general check and planted faults, with all processes
    IVX_HMI=... tools/rig test @diagnostics//core/...         # the thinking alone
    IVX_HMI=... IVX_MANUAL=/a/checkout/of/ivx-manual-plugin tools/rig test //tests/node-plugin:diagnostics_manual_test
    IVX_HMI=... IVX_CAR_FAULTS=/a/checkout/of/nina-narratives/interfaces/car/car_faults.yaml tools/rig test      # and the systems of the car beside her contract
    IVX_HMI=... CMAKE=/the/target/SDKs/cmake tools/rig test       # and what CMakeLists.txt installs, where the machine's own cmake is older than 3.25
    IVX_HMI=... tools/rig run scripts/with-nina diagnostics   # with the real Nina
    IVX_HMI=... tools/rig generate                            # after a change of system/

On every push and pull request GitHub runs `tools/rig test` without the manual against one commit of ivx-hmi, the systems beside Nina's contract, `plugin.yaml`, what Nina reads, and whether the generated files and
`codes/standard.json` are as made ([the check](.github/workflows/check.yml); each run's summary names what did not run).

`tests/diagnostics_faults.cpp` plants the faults; `standin/standin.cc` has the lines that the stand-in reads.

`yocto/` is a layer for an image with this plugin (packages `ivx-plugin-diagnostics` and, for the emulator,
`ivx-diagnostics-stand-in`). The image's own layers know nothing of it.
In the emulator the car's signals are set as any other (`Vehicle.Body.Lights.Brake.IsDefect`), and the made-up control units
say what stands in `/etc/ivx/diagnostics-standin`.

Not there yet: a real diagnostic service, a real car's table, telling a new fault aloud by itself, and a run in an image.
