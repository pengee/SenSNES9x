# Controller support: what the unit can do, and the plan

Not built yet — this is what the investigation found and the shape of what comes next. SenSNES9x (and
SensNES before it) plays via the touchscreen today.

## A Bluetooth pad paired to the unit: does not work

The head unit's Bluetooth stack is the Mitsubishi one, and it only registers **HFP, AVRCP, A2DP, DUN and PAN** —
there is no HID host and no BLE anywhere in it, and `hid.dll` is not there to call. A modern pad (Xbox, PlayStation,
Switch-class) needs exactly the role the unit does not have. As configured the unit never advertises or accepts an
inbound link either (`MasterOnly`), so a pad cannot even start pairing. A speculative side door exists — the vendor
`NDeviceLib.dll` exports classic-SPP functions, which an 8BitDo-style pad in serial mode might use — but the API is
undocumented for third-party apps and it is not a bet worth taking.

## A phone as the receiver: works, and someone has already proven it on this unit

[SensusAndroidAutoPlus](https://github.com/aaayd/SensusAndroidAutoPlus) runs on cars as a Homebrew tile and does the
whole chain this needs: it loads `ws2.dll` at runtime, talks TCP to a phone over Wi-Fi with `TCP_NODELAY`, and grants
itself past the unit's firewall from user mode through `fwpuclnt.dll`. The unit joins a phone hotspot from Settings
and gets an address; sound flows out to the phone and back for CarPlay and Android Auto head units this way.

One catch shapes the whole design: **the unit drops inbound connections unit-wide**. So the direction is inverted —
*SenSNES9x dials out to the phone*, which is precisely the proven direction and needs no inbound rule at all.

The pad pairs to the phone like it would to any Android device; the phone reads it with the standard Android gamepad
API. The Bluetooth question never touches the IHU.

## The shape of it

- **Network**: the phone runs its hotspot and the car joins it (Settings, once per hotspot). SenSNES9x connects as a
  TCP client to the phone, finding it as the default gateway, retrying every few seconds.
- **Protocol**: two bytes, no handshake — a marker and the SNES button bitmask (twelve bits, so the two bytes already there fit), sent on every change plus a slow
  keep-alive. The bits are the same `PAD_*` the touch pad already uses, so the engine path is untouched and already
  covered by the tests.
- **Unit side**: a `src/padnet.c` doing the socket work (runtime-loaded `ws2.dll` and `fwpuclnt.dll`, same as the
  AA+ host does), a receive thread that diffs the bitmask and feeds `game_pad()` — the same entry the QML pad calls;
  a toast when the controller comes and goes, and the on-screen pad hides while it is active.
- **Phone side**: a tiny sibling app — a TCP server showing its address on screen, polling any connected gamepad at
  50 Hz, keeping the screen awake. Sideloaded, no special permissions, any pad the phone can see.

## How it would be verified

The emulator harness gains `ws2.dll` stubs fed from a scripted byte queue: inject a START press and assert the screen
flips exactly as the touch path already does; drop the connection and assert the touch pad returns. Then a real pad
on a real phone in a real car. Latency over Wi-Fi LAN is a handful of milliseconds, which an SNES will never notice.
