"""What CMakeLists.txt installs has the standard codes beside the process, where the process looks for them: it is configured and installed
with empty stand-ins for Theia, Qt and ivx-hmi's libraries, so nothing is compiled. That a process finds them there and explains a code is
tests/diagnostics_faults.cpp.

    IVX_HMI=/a/checkout/of/ivx-hmi [CMAKE=/a/cmake] installed_test.py
"""
import json
import os
import pathlib
import re
import shutil
import subprocess
import sys
import tempfile

here = pathlib.Path(__file__).resolve().parent.parent
cmake = os.environ.get("CMAKE") or shutil.which("cmake")
needs = re.search(r"cmake_minimum_required\(VERSION ([\d.]+)\)", (here / "CMakeLists.txt").read_text())[1]
number = lambda v: [int(n) for n in v.split(".")[:2]]
has = cmake and re.search(r"version ([\d.]+)", subprocess.run([cmake, "--version"], check=True, capture_output=True, text=True).stdout)[1]
if not has or number(has) < number(needs):
    sys.exit(print(f"SKIP what CMakeLists.txt installs: it needs CMake {needs}, and here is {has or 'none'}; CMAKE names another"))

# Where ivx-hmi puts a plugin's process, by its own word.
said = (pathlib.Path(os.environ["IVX_HMI"]) / "plugins/plugin.cmake").read_text()
where = re.search(r"install\(TARGETS \$\{P_PACKAGE\} RUNTIME DESTINATION (\S+)\)", said)[1]

with tempfile.TemporaryDirectory() as tmp:
    tmp = pathlib.Path(tmp)
    for file, text in {
        "TheiaNodeConfig.cmake": 'function(theia_nanopb root message out)\n  file(WRITE ${out}/${message}.pb.c "")\nendfunction()\n'
                                 "foreach(t view_node runtime tombstone)\n  add_library(theia::${t} INTERFACE IMPORTED)\nendforeach()\n",
        "Qt6Config.cmake": "set(Qt6_Core_FOUND TRUE)\n",
        "Qt6ConfigVersion.cmake": "set(PACKAGE_VERSION_COMPATIBLE TRUE)\nset(PACKAGE_VERSION 6.12)\n",
        "nlohmann/json.hpp": "",
        "hmi/plugins/common/CMakeLists.txt": "add_library(ivx_plugin_pb INTERFACE)\nset_target_properties(ivx_plugin_pb PROPERTIES IVX_PROTO_ROOT here)\n",
        "hmi/vehicle/link/CMakeLists.txt": "add_library(vehicle_link INTERFACE)\n",
        "hmi/plugins/plugin.cmake": 'function(ivx_plugin name)\n  file(WRITE ${CMAKE_BINARY_DIR}/process.cpp "")\n  add_library(${name} STATIC ${CMAKE_BINARY_DIR}/process.cpp)\n'
                                    f'  install(PROGRAMS ${{CMAKE_BINARY_DIR}}/process.cpp DESTINATION {where} RENAME process)\nendfunction()\n',
    }.items():
        (tmp / file).parent.mkdir(parents=True, exist_ok=True)
        (tmp / file).write_text(text)
    for command in ([cmake, "-S", here, "-B", tmp / "build", f"-DTheiaNode_DIR={tmp}", f"-DQt6_DIR={tmp}", f"-DIVX_HMI={tmp}/hmi", f"-DNLOHMANN_JSON_INCLUDE={tmp}",
                     "-DIVX_DIAGNOSTICS_ENV=A=b", "-DCMAKE_INSTALL_PREFIX=/usr", "-DCMAKE_INSTALL_LIBEXECDIR=libexec"],
                    [cmake, "--install", tmp / "build"]):
        did = subprocess.run(command, env={**os.environ, "DESTDIR": str(tmp / "image")}, capture_output=True, text=True)
        if did.returncode:
            sys.exit(did.stdout + did.stderr)
    process = [f for f in (tmp / "image").rglob("process")]
    assert len(process) == 1, process
    table = json.loads((process[0].parent / "standard.json").read_text())
    title, group = table["codes"]["P0302"]
    assert title and table["groups"][group]["part"] == "engine" and table["groups"][group]["words"], (title, group)
    assert not list((tmp / "image").rglob("standin*")), "the stand-in is for the emulator alone"
    print(f"PASS installed: {process[0].parent.relative_to(tmp / 'image')}/standard.json, beside the process, explains {len(table['codes'])} codes")
