#!/usr/bin/env python3
"""Makes roms/senstest.sfc: the little SNES program the tests play with.

It is not taken from anywhere: 65816 code of our own in plain LoROM, so it may be passed on freely and the tests
can rely on it forever. What it does: the screen comes up red - that alone says our code is what drew it - and
each press of START alternates it between red and white. The mode lives in battery-backed RAM (with a frame
count beside it), so the tests can check that a save really persists - and that a second boot comes back to the
colour the first one left. Sound is not this ROM's promise: the fold gets its own unit test (tests/sound-math.py)
and the car stays the gate for the audio path, as it was for NES.

A fresh boot reads mode from SRAM, which the core fills with $60 at power on: $60 & 1 is 0, so the first screen
is red without any code needing to clear it.

  python tools/make-testrom-snes.py
"""
import os
import struct

HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.join(HERE, "..", "roms", "senstest.sfc")

# one little two-pass assembler, like the NES one: (name, operand), plus bare labels
WIDTH = {"xce": 1, "clc": 1, "clv": 1, "sei": 1, "nop": 1, "rti": 1, "rts": 1, "pha": 1, "pla": 1,
         "inx": 1, "dex": 1, "txa": 1, "tax": 1, "txs": 1,
         "sep30": 2, "lda_i": 2, "ldx_i": 2, "cmp_i": 2, "adc_i": 2, "eor_i": 2, "and_i": 2, "cpx_i": 2,
         "sta_zp": 2, "lda_zp": 2, "cmp_zp": 2, "sta_a": 3, "lda_a": 3, "and_a": 3,
         "jsr_a": 3, "jmp_a": 3, "sta_l": 4, "lda_l": 4,
         "beq_r": 2, "bne_r": 2, "bpl_r": 2, "bmi_r": 2}
BYTE = {"xce": b"\xFB", "clc": b"\x18", "clv": b"\xB8", "sei": b"\x78", "nop": b"\xEA", "rti": b"\x40",
        "rts": b"\x60", "pha": b"\x48", "pla": b"\x68", "inx": b"\xE8", "dex": b"\xCA",
        "txa": b"\x8A", "tax": b"\xAA", "txs": b"\x9A", "sep30": b"\xE2\x30",
        "lda_i": b"\xA9", "ldx_i": b"\xA2", "cmp_i": b"\xC9", "adc_i": b"\x69", "eor_i": b"\x49",
        "and_i": b"\x29", "cpx_i": b"\xE0", "sta_zp": b"\x85", "lda_zp": b"\xA5", "cmp_zp": b"\xC4",
        "sta_a": b"\x8D", "lda_a": b"\xAD", "and_a": b"\x2D", "jsr_a": b"\x20", "jmp_a": b"\x4C",
        "sta_l": b"\x8F", "lda_l": b"\xAF",     # the 65C816's own words: $8F stores an absolute long - $4F is EOR of
                                                 # one, $5F that with X, and an INC of one does not exist at all
        "beq_r": b"\xF0", "bne_r": b"\xD0", "bpl_r": b"\x10", "bmi_r": b"\x30"}

# zp $00: the pad as it was - $01/$03: the colour bytes to paint - $02: the mode.
# The pad read is the classic three: rising edges of START are (cur ^ old) & cur & bit.
CODE = [
    "start",
    ("xce",), ("clc",), ("sep30",), ("sei",), ("ldx_i", 0xFF), ("txs",),
    ("lda_i", 0x01), ("sta_a", 0x4200),                      # NMI on - which is also what makes the console read
                                                             # the pads into $4218/$4219 by itself each frame
                                                             # (our NMI vector is a plain RTI, see the vectors below)
    ("sta_a", 0x4215), ("lda_i", 0x00), ("sta_a", 0x4215),  # a latch pulse the pads way: the controllers are
                                                             # "plugged in" on the falling edge of it
    ("lda_i", 0x00), ("sta_a", 0x2105),                      # BGMODE 0, the one that needs no tiles for a backdrop
    ("lda_l", 0x786000), ("and_i", 0x01), ("sta_zp", 0x02),
    ("jsr_a", "colours"), ("jsr_a", "paint"),
    ("lda_i", 0x0F), ("sta_a", 0x2100),                      # INIDISP: all BGs off, brightness full - that is what
                                                             # fills the screen with colour zero
    "frame",
    ("lda_a", 0x4212), ("bpl_r", "frame"), ("lda_a", 0x4211),
    ("lda_a", 0x4219), ("eor_zp", 0x00), ("and_a", 0x4219), ("and_i", 0x10), ("beq_r", "nokey"),
    ("lda_zp", 0x02), ("eor_i", 0x01), ("sta_zp", 0x02), ("sta_l", 0x786000),   # flip the mode, into the battery too
    ("jsr_a", "colours"), ("jsr_a", "paint"),
    "nokey",
    ("lda_a", 0x4219), ("sta_zp", 0x00),
    ("lda_l", 0x786001), ("clc",), ("adc_i", 0x01), ("sta_l", 0x786001),   # a frame counted, where the battery keeps it
    ("jmp_a", "frame"),
    "colours",
    ("lda_zp", 0x02), ("cmp_i", 0x01), ("beq_r", "cw"),
    ("lda_i", 0x1F), ("sta_zp", 0x01), ("lda_i", 0x00), ("sta_zp", 0x03), ("rts",),   # $001F red
    "cw",
    ("lda_i", 0xFF), ("sta_zp", 0x01), ("lda_i", 0x7F), ("sta_zp", 0x03), ("rts",),   # $7FFF white
    "paint",
    ("ldx_i", 0x00),
    "pl",
    ("txa",), ("sta_a", 0x2121),                                                  # CGADD: one byte is the slot, 256 of them
    ("lda_zp", 0x01), ("sta_a", 0x2122), ("lda_zp", 0x03), ("sta_a", 0x2122),     # ...CGDATA takes it low first
    ("inx",), ("cpx_i", 0x20), ("bne_r", "pl"), ("rts",),
]

WIDTH["eor_zp"] = 2
BYTE["eor_zp"] = b"\x45"


def assemble(origin):
    addr, labels = origin, {}
    for item in CODE:
        if isinstance(item, str):
            labels[item] = addr
        else:
            addr += WIDTH[item[0]]
    out = bytearray()
    for item in CODE:
        if isinstance(item, str):
            continue
        m, a = (item[0], item[1] if len(item) > 1 else 0)
        if m.endswith("_r"):
            rel = labels[a] - (origin + len(out) + 2)
            assert -128 <= rel <= 127, "branch too far at " + m
            out += BYTE[m] + struct.pack("<b", rel)
        elif m in ("jsr_a", "jmp_a"):
            out += BYTE[m] + struct.pack("<H", labels[a])
        elif m.endswith("_i"):
            out += BYTE[m] + bytes([a])
        elif m.endswith("_zp"):
            out += BYTE[m] + bytes([a])
        elif m.endswith("_a"):
            out += BYTE[m] + struct.pack("<H", a)
        elif m.endswith("_l"):
            out += BYTE[m] + struct.pack("<I", a)[:3]
        else:
            out += BYTE[m]
    return out


code = assemble(0x8000)
assert len(code) < 0x00F0, "the program grew into the RTI stub"
bank = bytearray(0x8000)
bank[0: len(code)] = code
bank[0x00F0] = 0x40                                          # one ready RTI, for NMI and IRQ alike

title = b"SENSTEST"
bank[0x7FC0: 0x7FC0 + len(title)] = title                    # the name, where the title lives
bank[0x7FD4] = 0x00                                          # (unused feature byte)
bank[0x7FD5] = 0x20                                          # LoROM, plain: the core reads map+device here
bank[0x7FD6] = 0x00                                          # ROMType: no chip of any kind
bank[0x7FD7] = 0x07                                          # ROMSize: 2^(7+10) = 128 kB - the core calls anything
                                                             # with a smaller exponent "corrupt or invalid", so the
                                                             # 32 kB program below is mirrored out to 128 kB
bank[0x7FD8] = 0x03                                          # SRAMSize: (1<<(3+3))*128 = 8 kB - what tests/.sav grows to
bank[0x7FD9] = 0x01                                          # destination: North America, so NTSC and 60
bank[0x7FDA] = 0x30                                          # standard pad
bank[0x7FDC: 0x7FDE] = b"\x00\x00"                           # no chip id
bank[0x7FDE: 0x7FE2] = b"\xFF\xFF\xFF\xFF"                   # the checksum fills in after

summed = sum(struct.unpack("<%dH" % (0x8000 // 2), bytes(bank)))
while summed >> 16:
    summed = (summed & 0xFFFF) + (summed >> 16)              # fold the carries the header way
check = (~summed) & 0xFFFF
bank[0x7FDE: 0x7FE0] = struct.pack("<H", check)
bank[0x7FE0: 0x7FE2] = struct.pack("<H", (~check) & 0xFFFF)

bank[0x7FFA: 0x7FFC] = struct.pack("<H", 0x80F0)             # NMI: the RTI
bank[0x7FFC: 0x7FFE] = struct.pack("<H", 0x8000)             # RESET - one byte off and the CPU starts nowhere
bank[0x7FFE: 0x8000] = struct.pack("<H", 0x80F0)             # IRQ: the RTI too

os.makedirs(os.path.dirname(OUT), exist_ok=True)
with open(OUT, "wb") as f:
    f.write(bank * 4)                                        # four times over, as LoROM mirrors a small cart
print("%s: %d bytes, %d bytes of program" % (os.path.relpath(OUT, HERE), len(bank) * 4, len(code)))
