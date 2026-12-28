#!/usr/bin/env python3
"""The fold in src/sound.c, proved on a PC with a tone made of nothing but sin(): a 440 goes in at 32040 and a
440 comes out at 32000 - the pitch kept, the loudness kept, silence only where there was nothing to read. The
SPC inside a real game cannot boot here (v1 keeps the core's own start-up to the emulator harness), so this is
the sound path's proof until the car listens - which is where SensNES's sound really passed too.

  python tests/sound-math.py        needs: pip install ziglang
"""
import math
import os
import subprocess
import sys

HERE = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
OUT = os.path.join(HERE, "build")
EXE = os.path.join(OUT, "soundmath.exe" if os.name == "nt" else "soundmath")
WAVE = 32000
fails = []


def check(what, ok, extra=""):
    print(("ok    " if ok else "FAIL  ") + what + ("" if ok else ": " + extra))
    if not ok:
        fails.append(what)


def pitch(samples, rate):
    """the loudest f near 440, by Goertzel - a sine stays a sine, so one bin says it all"""
    best, found = -1.0, 0.0
    f = 439.4
    while f <= 440.61:
        c = 2.0 * math.cos(2.0 * math.pi * f / rate)
        s1 = s2 = 0.0
        for s in samples:
            s1, s2 = s + c * s1 - s2, s1
        p = s1 * s1 + s2 * s2 - c * s1 * s2
        if p > best:
            best, found = p, f
        f += 0.02
    return found


def tone(what, args):
    lines = subprocess.run([EXE] + args, capture_output=True, text=True, timeout=180).stdout.split("\n")
    samples = [int(x) for x in lines[0].split()]
    tail = lines[1].split()
    check(what + ": a whole second of it comes out, at WAVE_RATE", len(samples) == WAVE, "%d frames" % len(samples))
    core = samples[128:-128]                       # the edges carry the fold's rounding, like everywhere else
    peak = max(abs(s) for s in core)
    check(what + ": as loud as it went in", 18600 <= peak <= 20600, "peak %d" % peak)
    f = pitch(core, WAVE)
    check(what + ": the pitch is the pitch that went in", abs(f - 440.0) <= 0.4, "%.2f Hz" % f)
    check(what + ": the ring drains, never jams", 0 <= int(tail[1]) < 8192, "level %s left" % tail[1])


def main():
    os.makedirs(OUT, exist_ok=True)
    build = subprocess.run([sys.executable, "-m", "ziglang", "cc", "-O2", "-w", "-I", os.path.join(HERE, "src"),
                            os.path.join(HERE, "tests", "sound-harness.c"), os.path.join(HERE, "src", "sound.c"),
                            "-o", EXE], capture_output=True, text=True)
    if build.returncode:
        sys.exit(build.stderr.strip() or "zig cc could not build the harness")
    tone("32040 -> 32000, the core's own rate", ["pitch", "32040", "440", "1"])
    tone("64080 -> 32000, a speedhack game's doubled rate", ["pitch", "64080", "440", "1"])
    tone("999999999 -> 32000, a rate out of all reason", ["fallback", "440", "1"])

    out = subprocess.run([EXE, "halt"], capture_output=True, text=True, timeout=120).stdout.split()
    check("a halted game: silence, and the ring keeps what it holds", out[1] == "0" and out[3] == "512", " ".join(out))

    out = subprocess.run([EXE, "underrun"], capture_output=True, text=True, timeout=120).stdout.split()
    heard, last, level = int(out[1]), int(out[3]), int(out[5])
    check("an underrun: the hundred frames that were there, then nothing", 90 <= heard <= 101 and 90 <= last <= 110,
          "heard %d of 100, the last at %d" % (heard, last))
    check("and the ring is empty after it, with no old sound read twice", level == 0, "%d left" % level)

    sys.exit("FAILED: %s" % fails if fails else 0)


if __name__ == "__main__":
    main()
