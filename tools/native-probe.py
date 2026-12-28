#!/usr/bin/env python3
"""Builds tools/native-probe.c with the very same engine files build.py uses, for this PC, and runs it on the test ROM.
The emulated run (tests/emulate.py) is the real gate; this one answers quickly when the core on the unit behaves oddly.

  python tools/native-probe.py [rom]
"""
import glob
import os
import subprocess
import sys
from concurrent.futures import ThreadPoolExecutor

HERE = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, HERE)
import build  # noqa: E402  - for engine_files() and the include dirs
import toolchain  # noqa: E402 - lives next to it; the same zig we compile the unit build with

OUT = os.path.join(HERE, "build", "probe")
os.makedirs(OUT, exist_ok=True)
CC = toolchain.zig("cc")
FLAGS = ["-target", "x86_64-windows-gnu", "-O1", "-w", "-fsigned-char", "-fwrapv", "-fno-strict-aliasing",
         "-I", os.path.join(build.CORE, "src"), "-I", build.SRC, "-I", os.path.join(build.CORE, "libretro"),
         "-I", os.path.join(build.LCOMM, "include"),
         "-D__LIBRETRO__", "-DINLINE=inline", "-DPATH_MAX=1024",
         "-DHAVE_RPNG", "-DHAVE_RWEBP", "-DHAVE_RDDS", "-DFRONTEND_SUPPORTS_RGB565"]


def obj(f):
    o = os.path.join(OUT, "o", os.path.relpath(f, HERE)[:-2] + ".obj")
    os.makedirs(os.path.dirname(o), exist_ok=True)
    return o


def one(o):
    r = subprocess.run(CC + FLAGS + ["-c", "-o", o[1], o[0]], capture_output=True, text=True)
    return r.returncode, (os.path.relpath(o[0], HERE) + "\n" + r.stderr.strip()) if r.stderr.strip() else ""


jobs = [(f, obj(f)) for f in build.engine_files()]
jobs.append((os.path.join(HERE, "tools", "native-probe.c"), os.path.join(OUT, "probe.obj")))
todo = [j for j in jobs if not os.path.isfile(j[1]) or os.path.getmtime(j[1]) < os.path.getmtime(j[0])]
print("compiling %d files for the PC" % len(todo))
with ThreadPoolExecutor(min(12, os.cpu_count() or 4)) as pool:
    results = list(pool.map(one, todo))
for code, text in results:
    if text:
        print(text)
if any(code for code, _ in results):
    sys.exit("COMPILE FAILED")
exe = os.path.join(OUT, "native-probe.exe")
rsp = os.path.join(OUT, "objects.rsp")            # 509 object names do not fit on a Windows command line
with open(rsp, "w") as f:
    f.write("\n".join('"%s"' % j[1].replace("\\", "/") for j in jobs))
subprocess.check_call(CC + ["-o", exe, "@" + rsp])
rom = sys.argv[1] if len(sys.argv) > 1 else os.path.join(HERE, "roms", "senstest.sfc")
r = subprocess.run([exe, rom], cwd=OUT, capture_output=True, text=True)
print(r.stdout, end="")
if r.stderr.strip():
    print(r.stderr.strip()[:2000])
from PIL import Image
for n in (10, 240):
    try:
        im = Image.open(os.path.join(OUT, "frame%d.ppm" % n)).convert("RGB")
    except OSError:
        print("frame", n, ": no picture")
        continue
    print("frame", n, ":", im.getcolors(100)[:3])
