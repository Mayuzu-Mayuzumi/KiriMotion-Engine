# SPDX-License-Identifier: MPL-2.0
"""Compile only the pinned upstream TJS2 core for the generated fixture test."""
from concurrent.futures import ThreadPoolExecutor
import os
from pathlib import Path
import re
import shlex
import subprocess
import sys


def build_vm(src, work, verified):
    def run(cmd, cwd=work):
        subprocess.run(cmd, check=True, cwd=cwd)

    for grammar in ("tjs", "tjsdate", "tjspp"):
        run(["bison", str(src/"bison"/(grammar + ".y"))])
    run([sys.executable, "create_world_map.py", str(work/"tjsDateWordMap.inc")],
        cwd=src/"script")

    names = re.findall(r"^    (tjs[\w-]*\.cpp)$", (src/"CMakeLists.txt").read_text(), re.M)
    if len(names) != 35:
        raise RuntimeError("Unexpected TJS2 source list")
    sources = [src/name for name in names] + sorted(work.glob("*.tab.cpp"))
    sources.append(Path(__file__).resolve().with_name("test_startup_vm.cpp"))
    flags = ["c++", "-std=c++17", "-O0", "-pthread", "-DTJS_TEXT_OUT_CRLF",
             "-D__STDC_CONSTANT_MACROS", "-DUSE_UNICODE_FSTRING",
             "-I" + str(src), "-I" + str(work)]
    if verified:
        sources.append(Path(__file__).resolve().with_name("test_vm_cursor.cpp"))
        flags.append("-I" + str(Path("archive/Sources").resolve()))
    flags += shlex.split(os.environ.get("VM_CPPFLAGS", ""))
    # tjsConfig includes tjsTypes inside namespace TJS. Load standard headers
    # globally first. Reuse the same prefix for the core and the fixture host.
    prefix = work/"prefix.h"
    prefix.write_text("".join("#include <" + h + ">\n" for h in
                      ("cstdint", "cstddef", "sys/types.h", "algorithm", "limits",
                       "cassert", "boost/locale.hpp", "spdlog/spdlog.h")))
    run(flags + ["-x", "c++-header", str(prefix), "-o", str(prefix)+".gch"])
    def compile_one(source):
        obj = work/(source.stem + ".o")
        run(flags + ["-include", str(prefix), "-c", str(source), "-o", str(obj)])
        return str(obj)
    with ThreadPoolExecutor(max_workers=min(4, os.cpu_count() or 1)) as pool:
        objects = list(pool.map(compile_one, sources))
    return objects + shlex.split(os.environ.get("VM_LIBS","-lspdlog -lfmt -lonig -pthread"))
