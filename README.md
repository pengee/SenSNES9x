# SenSNES9x

A Super Nintendo emulator for Volvo Sensus head units: Windows CE 7, ARM, Qt 5.1. The engine is
[snes9x2010](https://github.com/libretro/snes9x2010) (libretro core), chosen because it is plain C and compiles
cleanly on this toolchain - the only serious SNES core that does. No game files are included: the app plays
`.sfc` and `.smc` files you put on a USB stick.

> [!CAUTION]
> **Only play while parked.** Unofficial software can damage the head unit; you use this at your own risk.
> Only play games you have a right to own.

**For IHU 3.0, 3.1 and 3.2.** It works on a car with 3.2. On a 3.0 nobody has tried it: it is built for that
processor too, and runs on an emulated one. It sits next to [SensNES](https://github.com/pengee/SensNES) in the
app list; they are separate apps with separate saves.

## Install

**Already have [Homebrew](https://github.com/aaayd/SPAppstore)?** Install **SenSNES9x** from its app list. You do
not need a USB stick for the app itself - only for the games.

Otherwise, you need a USB stick formatted as **FAT32**.

1. Download the `.vbf` file from the [latest release](../../releases/latest).
2. Copy it to the **root** of the USB stick, not into a folder. Remove any other `.vbf` files from the stick.
3. Plug the stick into the car.
4. The car offers a **Gracenote** update. That is this app: install it.
5. When it has finished installing, leave the USB stick in, lock the car and leave it for **4-5 minutes**.
6. Unlock the car and turn it back on. Check that **SenSNES9x** is among your apps.
7. Once you see it there, you can take out the USB stick.

If the car says *"a newer version is installed"*, [build it yourself](#build) with higher letters.

## Play

Put `.sfc` (or `.smc`) files on a USB stick, plug it in, and open SenSNES9x: it lists the games it found. Tap one;
the game goes to full screen by itself a second later. The picture keeps its 4:3 shape at the top, the pad below.
Made small, it stays small and the game waits; tap it to go on.

| | |
|---|---|
| stick | the D-pad |
| Y X over B A | the four round buttons, as on the pad |
| L, R | along the top edge of the pad, for the index fingers |
| SELECT, START | as on a pad |
| S1 S2 S3 / L1 L2 L3 | save and load a state, three slots |
| RESET | start the game over (the battery save is kept) |
| MENU | battery saved, back to the list |

| <img src="docs/img/smk.jpg" width="300" alt="Super Mario Kart: two screens at once"> | <img src="docs/img/po.jpg" width="300" alt="Super Punch-Out!!"> | <img src="docs/img/SenSNES9x-Aladdin.gif" width="250" align="middle" alt="Disney's Aladdin in motion"> |
|---|---|---|

**A phone makes a real controller.** A Bluetooth pad cannot pair with the unit itself, but it pairs
to any Android phone: install the [PadLink](https://github.com/pengee/Sensus-PadLink) app there, turn the
phone's hotspot on and join it from the car's Settings. SenSNES9x calls the phone, draws the SNES pad
on its screen (all twelve buttons; a pad paired to the phone will ride along in a later PadLink release), and
the unit's own touch pad steps back — the
saves and MENU stay on the dash. One phone app for every app on the unit: the buttons on the wire are the
libretro ids. And a wired Xbox One-class pad in the car's USB socket works with no phone at all — the driver
rides inside this app. Details: [docs/controller-support.md](docs/controller-support.md).

A game's battery save (progress in games like Chrono Trigger) is kept automatically when you leave the game or turn
the car off. SenSNES9x keeps its own files (saves, states) in its data folder, not on the USB stick.

While a game runs, SenSNES9x asks the unit for its speakers; the radio gives way and comes back when you leave the
game, make the tile small, or pull the stick out.

## Build

Python 3.9 or later and `pip install ziglang`.

```sh
python build.py package     # build/pkg: the app folder as it sits on the unit
python build.py repo        # packages/ and spappstore.json, for Homebrew
python build.py car <XX>    # the VBF for a USB stick
```

The tests run the real `SenSNES9x.exe` on an emulated head unit, the real sound fold on a tone, and the real `qml/`
on your PC:

```sh
pip install pillow unicorn PySide6_Essentials
python tools/make-testrom-snes.py   # makes roms/senstest.sfc, our own little SNES program
python tests/emulate.py             # CPU=A9; also CPU=A15 python tests/emulate.py
python tests/sound-math.py          # the 32040 -> 32000 fold, proved on a made tone
python tests/controls.py            # pictures of every screen in build/controls
```

## How it is put together

`src/game.c` runs the core on its own thread and hands over the picture - the SNES one changes size with the game's
mode, so the staging (512x478, the biggest there is) publishes its size with every frame; `src/screen.c` draws it
over Qt's own with OpenGL ES; `src/sound.c` and `src/wave.c` move the audio (the core's 32040 Hz folded to the
unit's 32000, including the car's leave to make any); `src/romdb.c` scans the USB sticks; `src/shell.cpp` and
`qml/` are the screen and the HMI handshake. `ihu/` is the toolchain and the Sensus SDK, shared with
[SensusDoom](https://github.com/aaayd/SensusDoom). Whose work each part is: [THIRD-PARTY.md](THIRD-PARTY.md).

**This app is that recipe, run.** It was copied from [SensNES](https://github.com/pengee/SensNES) the way
SensNES was copied from SensusDoom: `engine/` swapped and `engine_files()` pointed at the new core, the small
host (`src/libretro_host.c`) rewritten for what this core asks - it wants its game as a memory buffer and names
its sample rate from the AV info - the pacing, saves and dynamic picture sizes in `src/game.c`, and the twelve-
button pad in `qml/`. Everything else carried over. The next core follows the same road; the README's recipe in
SensNES says which lessons came dear.

Why a Bluetooth pad can never pair with this unit, and the two controllers that do work instead (a phone over
Wi-Fi, a wired Xbox pad over USB), are written up in [docs/controller-support.md](docs/controller-support.md).
