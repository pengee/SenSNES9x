# Controller support: the phone is the controller (PadLink), and a wired Xbox pad

Built. SenSNES9x dials a phone over Wi-Fi and the phone becomes a controller — its touchscreen shows
the SNES skin SenSNES9x sends it (all twelve buttons; a Bluetooth pad paired to the phone rides along
in a later PadLink release; the wire already carries it). The same
protocol ([PadLink protocol.md](https://github.com/pengee/Sensus-PadLink/blob/main/protocol.md)) serves
any app on the head unit with one phone app — NES, GBA and N64 ports or a Moonlight-style game stream
all just ship their own skin and speak the same bytes. A wired Xbox One-class pad in the car's USB
socket works too, with no phone and no network (below).

## A Bluetooth pad paired to the unit: does not work

The head unit's Bluetooth stack is the Mitsubishi one, and it only registers **HFP, AVRCP, A2DP, DUN
and PAN** — no HID host, no BLE, and `hid.dll` is not there to call. A modern pad (Xbox, PlayStation,
Switch-class) needs exactly the role the unit does not have. As configured (`XCBTStack.MasterOnly`)
the unit never accepts an inbound link either, so a pad cannot even start pairing. The vendor
`NDeviceLib.dll` exports classic-SPP functions, but the API is undocumented for third-party apps and
not a bet worth taking. Evidence: the QJ registry capture from SensusProbe and the PCap corpus of the
install/update research — the unit joins a phone hotspot and outbound TCP works, inbound is dropped
unit-wide.

## The phone relay: proven, and now built

[SensusAndroidAutoPlus](https://github.com/aaayd/SensusAndroidAutoPlus) runs on cars as a Homebrew
tile and does the whole chain this needs: it loads `ws2.dll` at runtime, talks TCP to a phone over
Wi-Fi with `TCP_NODELAY`, and grants itself past the unit's firewall from user mode through
`fwpuclnt.dll`. The unit joins a phone hotspot from Settings and gets an address.

One catch shapes the design: **the unit drops inbound connections unit-wide**. So the direction is
inverted — *SenSNES9x dials out to the phone*, found on a USB stick as `PadLink-server.txt`, from
`data\padlink.txt`, or as the default gateway. The pad pairs to the phone like to any Android
device; the IHU's Bluetooth is never involved.

## How it is built

- **Protocol** — [PadLink v1](https://github.com/pengee/Sensus-PadLink/blob/main/protocol.md), specced
  once, shared by all apps. Framed messages; the app pushes a **skin** (a PNG and a JSON map of
  button zones); the phone answers with 16-byte `INPUT` reports: a libretro button bitmask (B=0 …
  R3=15 — the same ids the touch pad and `plat.h` use, so the SNES' twelve all ride: B/Y on 0/1,
  A/X on 8/9, L/R on 10/11), four analog axes, and a keep-alive every 2 s. The layout hash is MD5
  over the wire bytes of image + manifest, so a reconnect costs no PNG transfer.
- **Unit side** — [`src/padlink.c`](../src/padlink.c) (vendored from
  [PadLink/unit](https://github.com/pengee/Sensus-PadLink/tree/main/unit), self-contained): runtime-loaded `ws2.dll`/`iphlpapi.dll`/
  `fwpuclnt.dll`, a receive thread that diffs each `INPUT` and feeds `game_pad()` — the same entry
  the touchscreen uses, so the engine path is untouched. On silence (6 s) or disconnect it lifts
  every held bit; `padlink_active()` drives the screen.
- **Skin** — `assets/padlink/snes.png` and `snes.json`, drawn and measured by
  [`tools/make-padlink-skin.py`](../tools/make-padlink-skin.py), which writes the picture and the
  zones from the same coordinates so a zone can never sit beside its button. Replace the picture
  with drawn art if you like — then the zones have to follow it by hand.
- **Screen** — while the phone is live a toast says so and the QML touch pad and stick step back;
  what stays on the unit is the state shelf (saves, loads, RESET, MENU), so you never touch the
  screen to drive. No phone, no PadLink app: the touchscreen pad is there exactly as before.
- **Phone side** — the **PadLink** app ([PadLink/android](https://github.com/pengee/Sensus-PadLink/tree/main/android), Kotlin,
  sideloaded): a TCP server on port 47388, draws the skin the app sent (cached across sessions),
  multi-touch zones (any pad Android can see rides along in a later release, as RetroArch maps:
  SOUTH→B, EAST→A), screen kept awake. No special permissions; nothing leaves the hotspot.

To play: start the phone's hotspot and the PadLink app, join the hotspot in the car's Settings
(once per hotspot), open SenSNES9x. The toast confirms, the skin appears, play.

## A wired Xbox One pad, no phone

SenSNES9x also carries the `gamepad.dll` from [sensus-gamepad](https://github.com/AYastrebov/sensus-gamepad)
(MIT, see `third-party/gamepad/`): at boot it names the driver to the unit, and while an Xbox One-class
pad is in the USB socket the unit loads it and SenSNES9x reads it through a shared page (`src/ihupad.c`).
Buttons map by position — A→B, B→A, X→Y, Y→X, View→SELECT, Menu→START, shoulders, triggers and stick
clicks included — through the same `game_pad()` entry as everything else. No phone, no network, no
install: the pad rides with the game, and several emulators can each carry their own copy (the last
one started is the one whose driver answers; like a HID device, nothing needs unloading).

This driver worked in a real car on 2026-12-30 — in [SensNES](https://github.com/pengee/SensNES), through
a USB hub — and it is the same file and the same client here. `src/ihupad.c` and `ihupad.h` are vendored
with three marked deviations (it registers the driver from inside this very package; the entry points
are `ihupad_open`/`ihupad_read`, because the snes9x2010 engine owns the plain name `pad_read`; and the
enum wins over names pre-defined by zig-windows and by this app's `plat.h`). A fault in a driver takes
the unit with it, hence the client's three-strikes count before it stops trying — and after an
uninstall the name the unit was given points at a missing file, which is expected to be harmless
(dangling entry, driver simply not loaded); that and the key's persistence are the car tests still owed.

## How it is verified

The emulator harness ([`tests/emulate.py`](../tests/emulate.py)) stubs `ws2.dll`/`fwpuclnt.dll` fed
by a scripted phone and the driver's shared page: the handshake completes, the skin arrives
byte-identical, a START `INPUT` flips the test ROM's screen exactly like the touch path does, six
seconds of quiet lift every bit and restore the touch pad, and the gamepad's Menu and unplug behave
the same way on the page — 37 checks, green on both the A9 (IHU 3.0) and the A15 (IHU 3.2).
Bench-tested with the PC fake phone (`PadLink/tests/fake_phone.py`). A phone and pad in a real car
per app is the remaining gate: expect a handful of milliseconds over the hotspot, which an SNES will
never notice.
