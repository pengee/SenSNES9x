# Whose work this is

| Part | By | Licence |
|---|---|---|
| `engine/snes9x2010/` | The [Snes9x](https://www.snes9x.com/) team (Gary Henderson, Jerremy Koot, BearOso, OV2 and others) and the [libretro-snes9x2010](https://github.com/libretro/snes9x2010) port, commit `f373e23d6db29c82aacc1737054221562ea5a644`, unmodified, together with the `libretro-common` it vendors (that part zlib/libretro licensed). | the Snes9x licence, see `engine/snes9x2010/LICENSE.txt` and `LICENSE` |
| `roms/senstest.sfc` | our own, made for the tests by `tools/make-testrom-snes.py` | ours, free to pass on |
| `assets/` | the tile drawn here by `tools/make-icons.py` | ours |
| `ihu/openihu/` | [OpenIHU](https://github.com/x119/OpenIHU) (X119) | MIT, see `ihu/openihu/LICENSE` |
| start-up, HMI and toolchain code in `src/` and `ihu/`, `tools/deploy-vbf.py` | [Homebrew / SPAppstore](https://github.com/aaayd/SPAppstore); the HMI sequence follows sls13n's [sensus-sdk](https://github.com/sls13n/sensus-sdk) | GPL 2.0, see below |
| `repo-tool.py` | SPAppstore | PolyForm Noncommercial 1.0.0 |
| asking the car for leave to make sound, in `src/wave.c` | our own, music-only use of the unit's own `QtVictoriaIF.dll`; the interface - the exported names, the answers and the fact that the leave must be asked again every second - was first mapped for the community by [SensusAndroidAutoPlus](https://github.com/aaayd/SensusAndroidAutoPlus), of whose GPL-3 code nothing is used here | ours |
| the phone controller: `src/padlink.c|h`, the skin in `assets/padlink/` | our own [PadLink](https://github.com/pengee/Sensus-PadLink) - the protocol every app on the unit shares, vendored from its `unit/` | ours |
| the Xbox One pad: `src/ihupad.c`, `src/ihupad.h` (three marked deviations) and `gamepad.dll` in the package | [sensus-gamepad](https://github.com/AYastrebov/sensus-gamepad) (AYastrebov), v0.1.0-alpha `384b8f0`; the driver parses the pad's Gaming Input Protocol in Rust without unsafe code | MIT, see `third-party/gamepad/LICENSE` |

`SenSNES9x.exe` is mostly the Snes9x engine, so it may only travel as free software for personal use - which is how
this app and the Homebrew store ship it - and its source is offered with every release; build it with
`python build.py package` after `pip install ziglang`. The few GPL parts named above stay under the GPL 2.0 as well,
and nothing here is offered for commercial use. No ROMs other than our own test program are shipped.
Super Nintendo Entertainment System and Super NES are trademarks of Nintendo; this program is not affiliated with them.

The files taken from [SPAppstore](https://github.com/aaayd/SPAppstore) are under the PolyForm Noncommercial License there. Their author,
aaayd, allows the copies in `src/`, `ihu/`, `qml/`, `tools/` and `build.py` here to be used under the GPL 2.0 as well. SPAppstore itself keeps
its licence, and so does `repo-tool.py`, a separate program that is not part of the app.
