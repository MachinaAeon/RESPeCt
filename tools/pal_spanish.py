#!/usr/bin/env python3
"""Build a Spanish-text mod from your own Spanish PAL disc (SLES-02732).

    python pal_spanish.py "Resident Evil Survivor (Spain).bin" mods/espanol

The Spanish release has the same data layout as the USA one, so its data
files (room messages, item descriptions, the font, translated pictures)
go into the mod whole, by their disc names. The item names live in the
game's code, which can't be swapped, so they're read out of the PAL
TEST.BIN and written as text/GAME.txt in the USA entries' order.

Nothing from the game is in this script: it only copies from the disc you
give it, into a mods folder on your own computer.

The Spanish font puts its letters where the USA one has German and French
ones; text/CHARS.txt maps them, so ROOMS.txt / GAME.txt can be written
and edited with real Spanish letters.
"""
import os
import struct
import sys

# The data files the Spanish release changed (its code files can't be
# replaced; their text comes in through text/*.txt instead).
DATA_FILES = [
    "AEX.DAT", "B/BIGTIM.BIN", "B/MAPTIM.BIN", "B/STGBG2.BIN", "B/STGBG10.BIN",
    "CONFFILE.BIN", "EV_OBJ.DAT", "ITEMDAT.DAT", "OBJ.DAT", "OPTTIM.BIN",
    "ROOMENV.DAT", "SCR_TIM.BIN", "TITTIM.BIN", "TYPE_TIM.BIN",
]

# The font's cells, as the USA font names them (port/src/mods/modfs_texts.inc).
GLYPHS = [" ", "{_}", "▸", "{L2}", "{R2}", "{L1}", "{R1}", "△", "○", "×", "□", "▾",
          "0", "1", "2", "3", "4", "5", "6", "7", "8", "9", ":", ";", ",", "\"", "!", "?", "⁉"] + \
         [chr(c) for c in range(ord("A"), ord("Z") + 1)] + ["(", "/", ")", "'", "-", "·"] + \
         [chr(c) for c in range(ord("a"), ord("z") + 1)] + \
         ["Ä", "ä", "Ö", "ö", "Ü", "ü", "ß", "À", "à", "Â", "â", "È", "è", "É", "é", "Ê", "ê", "Ï", "ï",
          "Î", "î", "Ô", "ô", "Ù", "ù", "Û", "û", "Ç", "ç", "{S.}", "{T.}", "{A.}", "{R.}", "“", ".", "…",
          "{dash1}", "{dash2}", "+", "=", "&"]
assert len(GLYPHS) == 128

# Where the Spanish font differs: cell -> its letter.
SPANISH = {87: "Á", 88: "á", 89: "Í", 90: "í", 91: "Ó", 92: "ó", 93: "Ú", 94: "ú", 95: "¿", 96: "¡",
           97: "Ñ", 98: "ñ", 102: "º", 103: "ª", 104: "«", 105: "»", 106: "Ü", 107: "ü"}
NAMES = list(GLYPHS)
for g, ch in SPANISH.items():
    NAMES[g] = ch

PAL_TEST_BASE = 0x8006C108     # where the Spanish TEST.BIN loads (16 bytes below the USA one)
PAL_NAME_PTRS = 0x3AE04          # PAL TEST.BIN: the item names' pointers
# USA GAME.txt entry -> the pointer slot that uses it (the same slots in both).
ENTRY_SLOT = {1: 0, 2: 1, 3: 2, 4: 3, 5: 4, 6: 5, 7: 6, 8: 7, 9: 8, 10: 10, 11: 11, 12: 12, 13: 13,
              14: 14, 15: 15, 16: 16, 17: 20, 18: 21, 19: 22, 20: 23, 21: 24, 22: 30, 23: 31, 24: 32,
              25: 33, 26: 34, 27: 35, 28: 36, 29: 37, 30: 38, 31: 39, 33: 41, 34: 43, 35: 44, 36: 45,
              37: 46, 38: 47, 39: 48, 40: 49, 41: 52, 42: 53, 43: 54, 44: 55, 45: 64, 46: 65, 47: 66,
              48: 67, 49: 68, 50: 69, 51: 70, 52: 71, 53: 72, 54: 73, 55: 74, 56: 75, 57: 76, 58: 108,
              59: 111}


# The menus' strings the Spanish disc changed, which live in its code files:
# (file, USA address, Spanish disc's address, kind). Kinds: "w" a 16-bit text,
# copied; "a" the same with its accents dropped (a screen with the USA font);
# "n" an 8-bit small-font text, turned into the USA small font's codes
# (no accents); "b" a line the Spanish disc merged into the one before, blank;
# "t" an 8-bit text of the title's (its warnings and menu, the light gun's
# messages, the memory card screens), copied.
SCREENS = [
    ("OPTION.BIN", 0x800CC480, 0x800CC610, "n"), ("OPTION.BIN", 0x800CC48C, 0x800CC61C, "n"),
    ("OPTION.BIN", 0x800CC494, 0x800CC71C, "n"), ("OPTION.BIN", 0x800CC984, 0x800CCA9C, "n"),
    ("OPTION.BIN", 0x800CCB24, 0x800CCC3C, "n"), ("OPTION.BIN", 0x800CCB2B, 0x800CCC43, "n"),
    ("OPTION.BIN", 0x800CCB32, 0x800CCC4A, "n"), ("OPTION.BIN", 0x800CC8C0, 0x800CC9B0, "w"),
    ("OPTION.BIN", 0x800CC8CC, 0x800CC9D4, "w"), ("OPTION.BIN", 0x800CC8D4, 0x800CC9DC, "b"),
    ("OPTION.BIN", 0x800CC8E4, 0x800CC9E8, "w"), ("OPTION.BIN", 0x800CC8FC, 0x800CCA1C, "w"),
    ("OPTION.BIN", 0x800CC90C, 0x800CC9C0, "w"), ("OPTION.BIN", 0x800CC9C4, 0x800CCAC4, "w"),
    ("OPTION.BIN", 0x800CC9D0, 0x800CCADC, "w"), ("OPTION.BIN", 0x800CC9E8, 0x800CCAF4, "w"),
    ("OPTION.BIN", 0x800CCAE0, 0x800CC998, "w"), ("OPTION.BIN", 0x800CCB3C, 0x800CCC54, "w"),
    ("TEST.BIN", 0x800A2ECC, 0x800A3078, "w"), ("TEST.BIN", 0x800A2E84, 0x800A3038, "w"),   # the doors' messages
    ("TEST.BIN", 0x800A2EF4, 0x800A30D8, "w"), ("TEST.BIN", 0x800A2F14, 0x800A30A4, "w"),
    ("SCORE.BIN", 0x8006D92C, 0x8006D90C, "a"), ("SCORE.BIN", 0x8006D93C, 0x8006D924, "a"),   # the results' labels
    ("SCORE.BIN", 0x8006D948, 0x8006D930, "a"), ("SCORE.BIN", 0x8006D960, 0x8006D940, "a"),
    ("SCORE.BIN", 0x8006D978, 0x8006D954, "a"), ("SCORE.BIN", 0x8006D998, 0x8006D964, "a"),
    ("SCORE.BIN", 0x8006D9AC, 0x8006D984, "a"),
    ("TITLE.BIN", 0x8007FCB4, 0x8007FDC0, "w"), ("TITLE.BIN", 0x8007FCC0, 0x8007FDCC, "b"),   # the title screen's options
    ("TITLE.BIN", 0x8007FCD0, 0x8007FDD0, "w"), ("TITLE.BIN", 0x8007FCE0, 0x8007FDE0, "w"),
    ("TITLE.BIN", 0x8007FCE8, 0x8007FDE8, "b"), ("TITLE.BIN", 0x8007FCF8, 0x8007FDF4, "w"),
    ("TITLE.BIN", 0x8007FD10, 0x8007FE28, "w"), ("TITLE.BIN", 0x8007FEB0, 0x8007F828, "w"),
    ("TITLE.BIN", 0x8007FF0C, 0x80080020, "w"), ("TITLE.BIN", 0x8007FD8C, 0x8007FEA0, "n"),
    ("TITLE.BIN", 0x8007FEF4, 0x80080008, "n"), ("TITLE.BIN", 0x8007FEFB, 0x8008000F, "n"),
    ("TITLE.BIN", 0x8007FF02, 0x80080016, "n"),
    ("TITLE.BIN", 0x8007F248, 0x8007F3D4, "t"), ("TITLE.BIN", 0x8007F284, 0x8007F414, "t"), ("TITLE.BIN", 0x8007F2F4, 0x8007F480, "t"),
    ("TITLE.BIN", 0x8007F334, 0x8007F4C0, "t"), ("TITLE.BIN", 0x8007F3E4, 0x8007F570, "t"), ("TITLE.BIN", 0x8007F41C, 0x8007F59C, "t"),
    ("TITLE.BIN", 0x8007F450, 0x8007F5C0, "t"), ("TITLE.BIN", 0x8007F4E0, 0x8007F650, "t"), ("TITLE.BIN", 0x8007F510, 0x8007F680, "t"),
    ("TITLE.BIN", 0x8007F534, 0x8007F6A8, "t"), ("TITLE.BIN", 0x8007F574, 0x8007F6E4, "t"), ("TITLE.BIN", 0x8007F5A0, 0x8007F6FC, "t"),
    ("TITLE.BIN", 0x8007F5DC, 0x8007F73C, "t"), ("TITLE.BIN", 0x8007F614, 0x8007F768, "t"), ("TITLE.BIN", 0x8007F63C, 0x8007F77C, "t"),
    ("TITLE.BIN", 0x8007F660, 0x8007F79C, "t"), ("TITLE.BIN", 0x8007F690, 0x8007F7C0, "t"), ("TITLE.BIN", 0x8007FF9C, 0x800800B0, "t"),
    ("TITLE.BIN", 0x8007FFF4, 0x80080100, "t"), ("TITLE.BIN", 0x80080030, 0x8008012C, "t"), ("TITLE.BIN", 0x80080064, 0x80080150, "t"),
    ("TITLE.BIN", 0x800800F0, 0x80080240, "t"), ("TITLE.BIN", 0x80080120, 0x800801E4, "t"), ("TITLE.BIN", 0x80080188, 0x80080258, "t"),
    ("TITLE.BIN", 0x800801C0, 0x80080294, "t"), ("TITLE.BIN", 0x800801FC, 0x800802C0, "t"), ("TITLE.BIN", 0x80080224, 0x800802D4, "t"),
    ("TITLE.BIN", 0x80080268, 0x800802F0, "t"), ("TITLE.BIN", 0x800802B4, 0x8008032C, "t"), ("TITLE.BIN", 0x800802EC, 0x80080358, "t"),
    ("TITLE.BIN", 0x80080318, 0x80080258, "t"), ("TITLE.BIN", 0x80080350, 0x8008036C, "t"), ("TITLE.BIN", 0x80080388, 0x8008039C, "t"),
    ("TITLE.BIN", 0x80080480, 0x80080574, "t"), ("TITLE.BIN", 0x80080490, 0x80080591, "t"), ("TITLE.BIN", 0x800804A8, 0x80080591, "t"),
    ("TITLE.BIN", 0x800804CC, 0x800803E8, "t"), ("TITLE.BIN", 0x800804F0, 0x800805C0, "t"),
    ("TITLE.BIN", 0x8007F8A0, 0x8007FA2C, "t"), ("TITLE.BIN", 0x8007F920, 0x8007FAA4, "t"), ("TITLE.BIN", 0x8007F9A0, 0x8007FA2C, "t"),
    ("TITLE.BIN", 0x8007FA20, 0x8007FB2C, "t"), ("TITLE.BIN", 0x8007FAB8, 0x8007FBB8, "t"),
    ("TITLE.BIN", 0x8007FB0C, 0x8007FC08, "t"), ("TITLE.BIN", 0x8007FB84, 0x8007FC7C, "t"), ("TITLE.BIN", 0x8007FC04, 0x8007FCF8, "t"),
    ("TITLE.BIN", 0x8007FC44, 0x8007FD24, "t"),
]
# RESPeCt's own words: the slot lists' words the Spanish disc draws as pictures
# of its own font, which the memory card screens' font hasn't got (SALIR, and
# its words for Hit and Kill), in letters ("back" keyed by the USA code's
# address that writes it, save_screen.c); the light gun's question, shorter
# (the disc's runs past its box).
OWN_WORDS = [(0x8007D8EC, "fa2e002f001d00280025002efe"),   # SALIR
             (0x800804D8, "00300045004e004b0016"),         # Tiro:
             (0x800804E4, "001e003d0046003d004f"),         # Bajas (Kill: one letter more)
             (0x8007FA8C, "f80af5086e3c51105d596251105563644b10545f5e5455105160655e6451632f")]   # ¿La mira está donde apuntas?
PAL_OPTION_BASE = 0x800C4008     # where the Spanish OPTION.BIN loads
# OPTTIM.BIN holds the menus' font three times (TIMs at 384,312, 64x126, 4-bit:
# their texels here), and TITTIM.BIN four more, packed (the memory card screens
# draw those); the translation put its letters (cells 87 to 107, the font's
# rows 56 to 83, 128 bytes a row) in OPTTIM's first only.
OPTTIM_FONTS = (0xD3130, 0x19C930, 0x266130)
TITTIM_FONTS = (0x12B84, 0xA09FC, 0xD57D8, 0x10A1FC)   # packed TIMs
FONT_TIM, FONT_HEAD = 16192, 64      # a font's TIM: its header, then its texels
ES_ROWS = slice(56 * 128, 84 * 128)


def lz_unpack(s, at, size):
    """The title files' LZ: a u32 size, then groups of 8 items behind a flags
    byte (bit set: a literal byte; clear: a u16, distance << 5 | length - 3).
    (the size bytes at s[at:], the bytes it took), or None."""
    if at + 4 > len(s) or struct.unpack_from("<I", s, at)[0] != size:
        return None
    d, i, flags = bytearray(), at + 4, 0
    while len(d) < size:
        if not flags & 0x100:
            if i >= len(s):
                return None
            flags = s[i] | 0xFF00
            i += 1
        if flags & 1:
            if i >= len(s):
                return None
            d.append(s[i])
            i += 1
        else:
            if i + 2 > len(s):
                return None
            w = s[i] | s[i + 1] << 8
            dist, n = w >> 5, (w & 31) + 3
            i += 2
            if not dist:
                return None
            for _ in range(min(n, size - len(d))):
                d.append(d[-dist] if dist <= len(d) else 0)   # (before the start: zeros)
        flags >>= 1
    return bytes(d), i - at


def lz_pack(d):
    """d packed (greedy: the longest match, the nearest of those). Same as
    port/src/mods/pal_spanish.c."""
    out, i = bytearray(struct.pack("<I", len(d))), 0
    while i < len(d):
        fpos = len(out)
        out.append(0)
        flags = 0
        for bit in range(8):
            if i >= len(d):
                break
            best = bdist = 0
            for dist in range(1, min(i, 2047) + 1):
                m = 0
                while m < 34 and i + m < len(d) and d[i + m] == d[i + m - dist]:
                    m += 1
                if m > best:
                    best, bdist = m, dist
                    if m == 34:
                        break
            if best >= 3:
                out += struct.pack("<H", bdist << 5 | (best - 3))
                i += best
            else:
                flags |= 1 << bit
                out.append(d[i])
                i += 1
        out[fpos] = flags
    return bytes(out)


def put_letters(name, b, letters):
    """The translation's letters (OPTTIM's first font's rows) put in the other
    fonts of OPTTIM.BIN or TITTIM.BIN: a packed one, packed again where it was,
    if it still ends in the sector it ended in and only over its zeros after it."""
    b = bytearray(b)
    if name == "OPTTIM.BIN":
        for o in OPTTIM_FONTS[1:]:
            b[o + ES_ROWS.start:o + ES_ROWS.stop] = letters
    elif name == "TITTIM.BIN":
        # the title screen's pictures: four sets; the PAL release shows the
        # second (the translated words are there), the USA one the last
        b[0xD7000:0xD7000 + 0x34800] = b[0x6D800:0x6D800 + 0x34800]
        for at in TITTIM_FONTS:
            r = lz_unpack(b, at, FONT_TIM)
            if not r:
                continue
            font, used = bytearray(r[0]), r[1]
            font[FONT_HEAD + ES_ROWS.start:FONT_HEAD + ES_ROWS.stop] = letters
            packed = lz_pack(bytes(font))
            room = ((at + used + 2047) & ~2047) - at
            if len(packed) <= room and at + len(packed) <= len(b) and not any(b[at + used:at + len(packed)]):
                b[at:at + len(packed)] = packed
    return bytes(b)


_ACCENTS = "AaIiOoUu?!Nn" "eEe" "oa\"\"Uu" "OoUuUuCc"     # cells 87..114 without accents


def usa_layout(b):
    """OPTTIM.BIN's last two pictures (the US set's pad screens, the set
    RESPeCt shows) as the USA code reads them: the PAL disc keeps each alone
    (38 sectors), the USA one with a strip of its own last 66 columns for
    the next texture page (46 sectors). As pal_spanish.c's usa_layout."""
    first, pal, usa = 1496, 38, 46
    out = bytearray(b[:first * 2048])
    for k in range(2):
        part = b[(first + k * pal) * 2048:]
        tim = part[8:]
        cl = struct.unpack_from("<I", tim, 8)[0]
        il, _, _, w, h = struct.unpack_from("<IHHHH", tim, 8 + cl)
        tim = tim[:8 + cl + il]
        px = tim[8 + cl + 12:]
        strip = tim[:8 + cl] + struct.pack("<IHHHH", 12 + 66 * h, 832, 256, 33, h) +             b"".join(px[y * w * 2 + 254:y * w * 2 + 320] for y in range(h))
        out += (struct.pack("<III", 2, 12, 12 + len(tim)) + tim + strip).ljust(usa * 2048, b"\0")
    return bytes(out)


def plain_glyph(g):
    """A Spanish font cell with its accent dropped, as a font cell."""
    if not 87 <= g <= 114:
        return g
    c = _ACCENTS[g - 87]
    if c.isupper():
        return 29 + ord(c) - ord("A")
    if c.islower():
        return 61 + ord(c) - ord("a")
    return {"?": 27, "!": 26}.get(c, 25)


def narrow_code(g):
    """A Spanish font cell as the USA small font's code (ASCII - 0x20)."""
    if 87 <= g <= 114:
        c = _ACCENTS[g - 87]
    elif g == 120:
        c = '"'
    elif g in (60, 121, 122):
        c = "."
    elif g < 128 and len(GLYPHS[g]) == 1:
        c = GLYPHS[g]
    else:
        c = " "
    return ord(c) - 0x20


class Disc:
    def __init__(self, path):
        self.f = open(path, "rb")
        self.files = {}
        pvd = self.sec(16)
        if pvd[1:6] != b"CD001":
            sys.exit(f"{path}: not a raw (2352-byte sector) PlayStation disc image")
        root = pvd[156:190]
        self.walk(struct.unpack_from("<I", root, 2)[0], struct.unpack_from("<I", root, 10)[0], "")

    def sec(self, lba, n=1):
        self.f.seek(lba * 2352)
        raw = self.f.read(2352 * n)
        out = []
        for i in range(n):
            s = raw[i * 2352:(i + 1) * 2352]
            out.append(s[24:24 + 2048] if s[15] == 2 else s[16:16 + 2048])
        return b"".join(out)

    def walk(self, lba, size, path):
        data = self.sec(lba, (size + 2047) // 2048)
        i = 0
        while i < len(data):
            n = data[i]
            if n == 0:
                i = (i // 2048 + 1) * 2048
                continue
            rec = data[i:i + n]
            i += n
            elba, esz = struct.unpack_from("<I", rec, 2)[0], struct.unpack_from("<I", rec, 10)[0]
            name = rec[33:33 + rec[32]]
            if name in (b"\x00", b"\x01"):
                continue
            name = name.decode("latin1").split(";")[0]
            if rec[25] & 2:
                self.walk(elba, esz, path + name + "/")
            else:
                self.files[path + name] = (elba, esz)

    def read(self, name):
        lba, size = self.files[name]
        return self.sec(lba, (size + 2047) // 2048)[:size]


def decode(d, o):
    out = []
    while True:
        c = struct.unpack_from("<H", d, o)[0]
        nxt = struct.unpack_from("<H", d, o + 2)[0]
        o += 2
        if c == 0xFFFF:
            return "".join(out)
        if c == 0xFFFE:
            out.append("{n}" if nxt == 0xFFFF else "\n")
        elif c == 0 and nxt in (0xFFFE, 0xFFFF):
            out.append("{sp}")
        elif c < len(NAMES):
            out.append(NAMES[c])
        elif c >> 8 == 0xFC:
            out.append("{color %d}" % (c & 0xFF))
        elif c == 0xFF00:
            out.append("{more}")
        else:
            out.append("{x%04X}" % c)


def main():
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    disc = Disc(sys.argv[1])
    if "SLES_027.32" not in disc.files:
        sys.exit("That isn't the Spanish disc (SLES-02732).")
    out = sys.argv[2]

    test = disc.read("TEST.BIN")
    h = 0xCBF29CE484222325
    for b in test:
        h = ((h ^ b) * 0x100000001B3) & 0xFFFFFFFFFFFFFFFF
    if h != 0x4DAF01E260EF3EA0:
        sys.exit("This PAL disc doesn't have the Tio Victor Spanish translation (v1.0.1) applied.")
    letters = disc.read("OPTTIM.BIN")[OPTTIM_FONTS[0]:][ES_ROWS]
    for name in DATA_FILES:
        dst = os.path.join(out, *name.split("/"))
        os.makedirs(os.path.dirname(dst), exist_ok=True)
        data = put_letters(name, disc.read(name), letters)
        with open(dst, "wb") as f:
            f.write(usa_layout(data) if name == "OPTTIM.BIN" else data)

    os.makedirs(os.path.join(out, "text"), exist_ok=True)
    with open(os.path.join(out, "text", "GAME.txt"), "w", encoding="utf-8", newline="\n") as f:
        f.write("# Item names, from the Spanish disc's TEST.BIN, in the USA order.\n")
        for entry, slot in sorted(ENTRY_SLOT.items()):
            ptr = struct.unpack_from("<I", test, PAL_NAME_PTRS + 4 * slot)[0] - PAL_TEST_BASE
            f.write(f"@{entry}\n{decode(test, ptr).strip(' ')}\n")
    opt, score, title = disc.read("OPTION.BIN"), disc.read("SCORE.BIN"), disc.read("TITLE.BIN")
    with open(os.path.join(out, "text", "SCREENS.txt"), "w", encoding="utf-8", newline="\n") as f:
        f.write("# The menus' strings from the Spanish disc: @address (USA), then the bytes the game reads.\n")
        for name, usa, es, kind in SCREENS:
            b, o = {"TEST.BIN": (test, es - PAL_TEST_BASE), "SCORE.BIN": (score, es - PAL_TEST_BASE),   # (SCORE and TITLE load where TEST does)
                    "TITLE.BIN": (title, es - PAL_TEST_BASE),
                    "OPTION.BIN": (opt, es - PAL_OPTION_BASE)}[name]
            f.write("@%08X\n" % usa)
            if kind == "b":
                f.write("0000ffff\n")
            elif kind in ("n", "t"):
                e = b.index(0xFF, o)
                f.write(bytes(c if c >= 0xF0 or kind == "t" else narrow_code(c) for c in b[o:e]).hex() + "ff\n")
            else:
                e = o
                while struct.unpack_from("<H", b, e)[0] != 0xFFFF:
                    e += 2
                codes = struct.unpack("<%dH" % ((e + 2 - o) // 2), b[o:e + 2])
                if kind == "a":
                    codes = [plain_glyph(c) for c in codes]
                f.write(struct.pack("<%dH" % len(codes), *codes).hex() + "\n")
        for usa, words in OWN_WORDS:
            f.write("@%08X\n%sff\n" % (usa, words))
    with open(os.path.join(out, "text", "UI.txt"), "w", encoding="utf-8", newline="\n") as f:   # RESPeCt's own words (the disc's are packed)
        f.write("# The inventory's labels, in RESPeCt's own Spanish (the Spanish disc's are in a packed file).\n"
                "@RETURN\n{color 2}Volver{color 0}\n@NO_ITEM\nVACÍO\n@FULLY_LOADED\nYa está cargada.\n")
    with open(os.path.join(out, "text", "CHARS.txt"), "w", encoding="utf-8", newline="\n") as f:
        f.write("# The Spanish font's letters (they sit where the USA font has German and French ones).\n")
        for g, ch in sorted(SPANISH.items()):
            f.write(f"{ch} {g}\n")
    import lang_bundle    # RESPeCt's own additions (as the exe's, port/res/espanol.bin)
    lang_bundle.apply(os.path.join(os.path.dirname(__file__), "..", "port", "res", "espanol.bin"), disc, out)
    print(f"Wrote the Spanish mod to {out}")


if __name__ == "__main__":
    main()
