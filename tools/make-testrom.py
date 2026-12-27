#!/usr/bin/env python3
"""Makes roms/sensustest.nes: the little program the tests play with.

It is not taken from anywhere: 6502 code of our own on mapper 2, so it may be passed on freely and the tests can rely
on it forever. What it does: the screen comes up red - that alone says our code is what drew it - and each press of
START alternates it between red and white; every frame counts in battery-backed RAM, so the tests can check that
saving a game really persists.

  python tools/make-testrom.py
"""
import os
import struct

HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.join(HERE, "..", "roms", "sensustest.nes")

# ---- a very small assembler: [(bytes..., label)] with two passes for the branches ----
OPS = {
    "sei": b"\x78", "cld": b"\xd8", "txs": b"\x9a", "tay": b"\x98",
    "lsr_a": b"\x4a", "rol_a": b"\x2a", "rti": b"\x40",
    "lda_imm": lambda v: b"\xa9" + bytes([v]), "ldx_imm": lambda v: b"\xa2" + bytes([v]),
    "ldy_imm": lambda v: b"\xa0" + bytes([v]), "tax": b"\xaa",
    "lda_abs": lambda v: b"\xad" + struct.pack("<H", v), "sta_abs": lambda v: b"\x8d" + struct.pack("<H", v),
    "eor_imm": lambda v: b"\x49" + bytes([v]), "eor_abs": lambda v: b"\x4d" + struct.pack("<H", v),
    "and_imm": lambda v: b"\x29" + bytes([v]), "and_abs": lambda v: b"\x2d" + struct.pack("<H", v),
    "inx_abs": lambda v: b"\xee" + struct.pack("<H", v),
    "beq_rel": None, "bmi_rel": None, "bpl_rel": None, "bne_rel": None, "jmp_abs": None,
    "lda_abs_y": None, "sta_abs_y": None,
}

# Two things this program has to respect, both learned the hard way against the vendored core, both plain true
# of the NES too and neither a reason to blame the emulator:
#
#   * The colour goes in all sixteen background slots, never just slot 0: CHR-RAM comes out of the core's
#     power-on with a random pattern (fceu's FCEU_MemoryRand, like real static) and our blank nametable shows
#     tile 0 of it, whose pixels hit colours 1-3 too. One slot red and a screen of garbage stays grey.
#   * The palette is written through $2006/$2007, never with direct $3Fxx stores: fceumm ties $3F00-$3FFF to
#     the $2000-$2007 port handlers by A&7, so a "sta $3F01" is a write to $2001 - it turns the screen off.
#     $2007 with the address in $3Fxx is the proper door: it takes address bits, and B2007 copies a value
#     written to $3F00 to all four colour-0 slots while it treats $3F04/$3F08/$3F0C as the open-bus echo,
#     so the loop below does $3F00, then every slot whose low two bits are not zero.
#
# $01 keeps the colour to paint, $02 the pad as it was. Sprites stay off: the power-on OAM is random like
# every other RAM and their palette ($3F11 and up) is left alone, so garbage sprites would paint zeroes.
CODE = [
    ("start", b""),
    ("sei",), ("cld",), ("ldx_imm", 0xFF), ("txs",),
    ("lda_imm", 0x00), ("sta_abs", 0x2000),                       # no NMI, no sprite-16
    ("lda_imm", 0x0E), ("sta_abs", 0x2001),                       # background on, sprites off
    # the triangle at about 440 Hz, forever: silence is what an idle APU makes anyway, and only a tone lets the
    # tests tell "bytes moved" from "sound moved" (test ROM bug and fold bug both look like a quiet car)
    ("lda_imm", 0x1F), ("sta_abs", 0x4015),                       # enable the channels: the core only loads a length
                                                                  # counter while the $4015 byte says the channel lives
    ("lda_imm", 0xF0), ("sta_abs", 0x4008),                       # linear counter held at 15: constant volume
    ("lda_imm", 0x0E), ("sta_abs", 0x400A),                       # period 14 low
    ("lda_imm", 0xF8), ("sta_abs", 0x400B),                       # period high 0 + the longest length: with the hold
                                                                  # bit up, $4008's bit 7, it is never counted down
    # the first picture, waited for but only so long: red says the vblank flag came, blue says it never did -
    # grey, from neither, is the CPU not running our code at all. All three tell the tests a different story.
    ("ldx_imm", 0xFF),
    ("outer",), ("ldy_imm", 0xFF),
    ("wait1",), ("lda_abs", 0x2002), ("bmi_rel", "seen"),
    ("dey",), ("bne_rel", "wait1"),
    ("dex",), ("bne_rel", "outer"),
    ("lda_imm", 0x21), ("sta_abs", 0x01),                         # blue, then the fill below: no vblank ever
    ("jmp_abs", "count"),
    ("seen",),
    ("lda_imm", 0x16), ("sta_abs", 0x01),                         # red: the tests read this as "my code is running"
    ("count",),
    ("lda_imm", 0x00), ("sta_abs", 0x03),                         # mode, in zero page (the pad: $00 read, $01 colour, $02 prev)
    ("sta_abs", 0x6000),                                          # and its copy in battery RAM, byte 0
    ("sta_abs", 0x6001),                                          # frames, byte 1
    ("sta_abs", 0x02),                                            # the pad as it was
    ("lda_imm", 0x3F), ("sta_abs", 0x2006), ("lda_imm", 0x00), ("sta_abs", 0x2006),
    ("lda_abs", 0x01), ("sta_abs", 0x2007),                       # colour 0: B2007 spreads it to all four
    ("ldx_imm", 1),
    ("paint0",), ("txa",), ("and_imm", 3), ("beq_rel", "next0"),  # $3F04/08/0C are only the echo
    ("lda_imm", 0x3F), ("sta_abs", 0x2006), ("txa",), ("sta_abs", 0x2006),
    ("lda_abs", 0x01), ("sta_abs", 0x2007),
    ("next0",), ("inx",), ("cpx_imm", 16), ("bne_rel", "paint0"),
    ("loop",),
    ("lda_abs", 0x2002), ("bpl_rel", "loop"),                     # one frame
    ("lda_imm", 0x01), ("sta_abs", 0x4016),                       # strobe the pad
    ("lda_imm", 0x00), ("sta_abs", 0x4016),
    ("ldx_imm", 8), ("pad",),
    ("lda_abs", 0x4016), ("lsr_a",),
    ("lda_abs", 0x00), ("rol_a",), ("sta_abs", 0x00),             # fceumm shifts A,B,SELECT,START,...: A ends bit7, START bit4
    ("dex",), ("bne_rel", "pad"),
    ("lda_abs", 0x00), ("eor_abs", 0x02), ("and_abs", 0x00),      # START, newly pressed
    ("and_imm", 0x10), ("beq_rel", "keep"),
    # flip the zero-page mode - not the battery copy, whose read is not to be trusted here - and choose its
    # colour by branching on the result: 0 red ($16), 1 white ($30). Indexing a table by the mode would work
    # on real hardware, but the point is the toggle, so keep it dead simple.
    ("lda_abs", 0x03), ("eor_imm", 0x01), ("sta_abs", 0x03),
    ("beq_rel", "red1"),
    ("lda_imm", 0x30), ("sta_abs", 0x01), ("jmp_abs", "repaint"),
    ("red1",), ("lda_imm", 0x16), ("sta_abs", 0x01),
    ("repaint",),
    ("lda_imm", 0x3F), ("sta_abs", 0x2006), ("lda_imm", 0x00), ("sta_abs", 0x2006),
    ("lda_abs", 0x01), ("sta_abs", 0x2007),
    ("ldx_imm", 1),
    ("paint1",), ("txa",), ("and_imm", 3), ("beq_rel", "next1"),
    ("lda_imm", 0x3F), ("sta_abs", 0x2006), ("txa",), ("sta_abs", 0x2006),
    ("lda_abs", 0x01), ("sta_abs", 0x2007),
    ("next1",), ("inx",), ("cpx_imm", 16), ("bne_rel", "paint1"),
    ("keep",),
    ("lda_abs", 0x00), ("sta_abs", 0x02),                         # remember the pad as it was
    ("lda_abs", 0x03), ("sta_abs", 0x6000),                       # battery byte 0 = the mode, kept fresh
    ("inx_abs", 0x6001),                                          # a frame counted, where the battery keeps it
    ("jmp_abs", "loop"),
]

OPS["dex"] = b"\xca"
OPS["dey"] = b"\x88"
OPS["inx"] = b"\xe8"
OPS["txa"] = b"\x8a"
OPS["inc_a"] = b"\x1c"
OPS["cpx_imm"] = lambda v: b"\xe0" + bytes([v])
INSN1 = ("sei", "cld", "txs", "tay", "lsr_a", "rol_a", "dex", "dey", "tax", "txa", "inx", "inc_a")


def assemble(origin):
    labels, addr = {}, origin
    for item in CODE:
        if len(item) == 1 and item[0] not in INSN1:               # a place on its own
            labels[item[0]] = addr
        elif len(item) == 1:
            addr += 1
        elif isinstance(item[0], str) and len(item) == 2 and isinstance(item[1], (bytes, bytearray)):
            labels[item[0]] = addr
            addr += len(item[1])
        elif item[0] in ("sei", "cld", "txs", "tay", "lsr_a", "rol_a", "dex"):
            addr += 1
        elif item[0].endswith("_rel"):
            addr += 2
        elif item[0].startswith(("lda_", "sta_", "eor_", "and_", "inx_")) or item[0].startswith(("ldx_imm", "lda_imm", "eor_imm", "and_imm", "ldy_imm", "cpx_imm")):
            addr += 2 if item[0].endswith("imm") else 3
        elif item[0] == "jmp_abs":
            addr += 3
        else:
            raise SystemExit("unknown op " + item[0])
    out = bytearray()
    for item in CODE:
        name = item[0]
        if len(item) == 1 and name in INSN1:
            out += OPS[name]
        elif len(item) == 1:
            pass
        elif isinstance(name, str) and len(item) == 2 and isinstance(item[1], (bytes, bytearray)):
            out += item[1]
        elif name.endswith("_rel"):
            base = {"beq_rel": 0xF0, "bmi_rel": 0x30, "bpl_rel": 0x10, "bne_rel": 0xD0}[name]
            rel = labels[item[1]] - (origin + len(out) + 2)
            assert -128 <= rel <= 127, "branch too far"
            out += bytes([base]) + struct.pack("<b", rel)
        elif name == "jmp_abs":
            out += b"\x4c" + struct.pack("<H", labels[item[1]])
        elif name == "lda_abs_y":
            out += b"\xb9" + struct.pack("<H", labels[item[1]])
        elif name == "sta_abs_y":
            out += b"\x99" + struct.pack("<H", item[1])
        elif name.endswith("_imm"):
            out += OPS[name](item[1])
        elif name.endswith("_abs") or name == "inx_abs":
            out += OPS[name](item[1])
        else:
            raise SystemExit("unknown op " + name)
    return out


code = assemble(0xC000)
assert len(code) < 0x3FF0, "the program grew into the vectors"
bank = bytearray(code) + bytearray(0x4000 - len(code))
bank[0x3F80] = 0x40                                              # a ready RTI, for NMI and IRQ alike
bank[0x3FFA:0x3FFC] = struct.pack("<H", 0xFF80)                   # NMI:  the bank ends at $FFFF, so $FFFA is 0x3FFA in it
bank[0x3FFC:0x3FFE] = struct.pack("<H", 0xC000)                   # RESET - one byte off and the CPU starts in the zero bank
bank[0x3FFE:0x4000] = struct.pack("<H", 0xFF80)                   # IRQ

# Byte 6: $20 = mapper 2 low nibble, $02 = battery (bit 1, not bit 0 - easy to get wrong, the core reads it as & 2).
# NES 2.0 (byte 7 & $0C = 8, which is how this core reads it too): byte 10 high nibble 7 = 8 KB battery-backed WRAM and
# byte 11 the same = 8 KB CHR-RAM - without byte 11 the core maps no pattern memory at all, the tile fetches read
# garbage and the screen never shows the colours the program means. Mapper 2 (UNROM), two 16K PRG banks.
ines = b"NES\x1a" + bytes([2, 0]) + b"\x22\x08" + b"\x00\x00\x70\x70" + bytes(4)
rom = ines + bytearray(0x4000) + bank                             # the switchable bank: never switched, all zeros
with open(OUT, "wb") as f:
    f.write(rom)
print("%s: %d bytes, %d bytes of program" % (os.path.relpath(OUT, HERE), len(rom), len(code)))
