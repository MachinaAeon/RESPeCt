#!/usr/bin/env python3
"""Build a French-text mod from your own French PAL disc (SLES-02744).

    python pal_french.py "Resident Evil - Survivor (France).bin" mods/francais

The French release draws its text with the USA font (its accents are the
USA font's own), but lays its files out otherwise: its room messages
(ROOMENV.DAT) are packed tighter, so they go into the mod as text
(text/ROOMS.txt, block by block, through the French TEST.BIN's table of
blocks), and its item names, which live in the game's code, are read out
of its TEST.BIN as text/GAME.txt in the USA entries' order, its doors'
messages and the results' labels as text/SCREENS.txt. The data files
it changed in place (the items' descriptions, the diaries, the maps) go
into the mod whole, by their disc names, and so do the movies whose
pictures carry its French subtitles, as raw sectors. The option and title
menus' words, laid out otherwise on that disc, and the menu words that are
pictures (left in English there too) are RESPeCt's own French.

Nothing from the game is in this script: it only copies from the disc you
give it, into a mods folder on your own computer.
"""
import os
import struct
import sys

from pal_spanish import Disc, GLYPHS, ENTRY_SLOT

# The data files the French release changed in place (same size and layout
# as the USA ones): disc name -> the name the mod gives it.
DATA_FILES = {
    "AEX.DAT": "AEX.DAT",
    "B/BIGTIM.BIN": "B/BIGTIM.BIN",
    "B/MAPTIM_F.BIN": "B/MAPTIM.BIN",
    "CONFFILE.BIN": "CONFFILE.BIN",
    "CONPAU.BIN": "CONPAU.BIN",
}

# The movies whose pictures have its subtitles (their sound is the USA one's).
MOVIES = ["M/DEMO11.STR", "M/DEMO27_1.STR", "M/DEMO4142.STR", "M/DEMO43_1.STR", "M/DEMOHANK.STR",
          "M/ENDING.STR", "M/OPENING.STR"]

PAL_TEST_BASE = 0x8006C108     # where the French TEST.BIN loads (as the Spanish one)
FR_ROOMENV_TABLE = 0x373C8     # French TEST.BIN: ROOMENV.DAT's blocks (sector of each)
FR_NAME_PTRS = 0x3B0B8         # French TEST.BIN: the item names' pointers

# The menus' strings (text/SCREENS.txt, by the USA string's address). The
# doors' messages, the results' labels and the title's messages are read
# from the French disc (file, its address there); the option and title
# menus' words, laid out otherwise there, are RESPeCt's own, in the French
# release's terms. Kinds as the Spanish builder's: "w" 16-bit codes, "a" the
# same without accents (the results' font), "n" the small font's 8-bit
# codes, "b" blank; and "t" the title's 8-bit codes; "g" the light gun's
# messages (the big font's 8-bit codes, its glyph's number + 0x10: its
# letters have the accents the small one lacks; 13-pixel lines, three to a
# box); "x" bytes as given (the slot list's QUITTER, as the French
# release's code writes it: keyed by the USA code's address).
SCREENS_FROM_DISC = [
    ("TEST.BIN", 0x800A2ECC, 0x800A3098, "w"), ("TEST.BIN", 0x800A2E84, 0x800A3054, "w"),
    ("TEST.BIN", 0x800A2EF4, 0x800A30C8, "w"), ("TEST.BIN", 0x800A2F14, 0x800A30F0, "w"),
    ("SCORE.BIN", 0x8006D92C, 0x8006D908, "a"), ("SCORE.BIN", 0x8006D93C, 0x8006D920, "a"),
    ("SCORE.BIN", 0x8006D948, 0x8006D92C, "a"), ("SCORE.BIN", 0x8006D960, 0x8006D948, "a"),
    ("SCORE.BIN", 0x8006D978, 0x8006D95C, "a"), ("SCORE.BIN", 0x8006D998, 0x8006D980, "a"),
    ("SCORE.BIN", 0x8006D9AC, 0x8006D994, "a"),
] + [("TITLE.BIN", usa, fr, "t") for usa, fr in [   # the title's messages and memory card screens' (8-bit codes)
    (0x8007F248, 0x8007F0FC), (0x8007F284, 0x8007F15C), (0x8007F2F4, 0x8007F1D0), (0x8007F334, 0x8007F21C),
    (0x8007F3E4, 0x8007F2E4), (0x8007F41C, 0x8007F31C), (0x8007F450, 0x8007F338), (0x8007F4E0, 0x8007F3D8),
    (0x8007F510, 0x8007F408), (0x8007F534, 0x8007F434), (0x8007F574, 0x8007F46C), (0x8007F5A0, 0x8007F48C),
    (0x8007F5DC, 0x8007F4C8), (0x8007F614, 0x8007F500), (0x8007F63C, 0x8007F518), (0x8007F660, 0x8007F544),
    (0x8007F690, 0x8007F56C), (0x8007FF9C, 0x8007FE64), (0x8007FFF4, 0x8007FEC8), (0x80080030, 0x8007FF00),
    (0x80080064, 0x8007FF20), (0x800800F0, 0x8007FFBC), (0x80080120, 0x8007FFDC), (0x80080188, 0x80080044),
    (0x800801C0, 0x80080080), (0x800801FC, 0x800800B8), (0x80080224, 0x800800CC), (0x80080268, 0x800800E8),
    (0x800802B4, 0x8008012C), (0x800802EC, 0x80080164), (0x80080318, 0x8008017C), (0x80080350, 0x800801B8),
    (0x80080388, 0x800801E0),
    # their slot list's words (save_screen.c n_save_BuildText)
    (0x80080480, 0x800802C8), (0x80080490, 0x800802D8), (0x800804A8, 0x800802EC), (0x800804CC, 0x80080310),
    (0x800804D8, 0x80080318), (0x800804E4, 0x80080320), (0x800804F0, 0x80080328)]]
# The file viewer's strings (CONPAU_E: packed in STAGPROG.BIN at 0x21800 on
# both discs, the French one unpacked at 0x800C41E8): the header of the text
# after reading a file, and the files' names, the USA ones' addresses in
# their table's order (11 in TEST.BIN, 2 in CONPAU_E).
CONPAU_E_PACKED = 0x21800
FR_CONPAU_E_BASE = 0x800C41E8
FR_FILE_HEADER = 0x800CF70C
FR_FILE_NAMES = 0x800CF7E4
USA_FILE_HEADER = 0x800CF380
USA_FILE_NAMES = [0x800A6ACC, 0x800A6A9C, 0x800A6B00, 0x800A6BE0, 0x800A6B20, 0x800A6BA0, 0x800A6C7C,
                  0x800A6B4C, 0x800A6B6C, 0x800A6BC4, 0x800A6C14, 0x800CF3A0, 0x800CF3DC]
SCREENS_OWN = [
    (0x800CC480, "n", "GAUCHE&DROITE"), (0x800CC48C, "n", "HAUT&BAS"), (0x800CC494, "n", "DEFAUT"),
    (0x800CC984, "n", "STEREO"), (0x800CCB24, "n", "TYPE A"), (0x800CCB2B, "n", "TYPE B"),
    (0x800CCB32, "n", "TYPE C"), (0x800CC8C0, "w", " SON"), (0x800CC8CC, "w", "LES"),
    (0x800CC8D4, "w", "TOUCHES"), (0x800CC8E4, "w", "REGLAGE"), (0x800CC8FC, "w", "ECRAN"),
    (0x800CC90C, "w", "QUITTER"), (0x800CC9C4, "w", "QUITTER"), (0x800CC9D0, "w", "QUITTER LA PARTIE ?"),
    (0x800CC9E8, "w", "{color 1}OUI{color 0}/{color 1}NON"), (0x800CCAE0, "w", "OPTIONS"),
    (0x8007FCB4, "w", " SON"), (0x8007FCC0, "w", "LUMIERE"), (0x8007FCD0, "w", "REGLAGE"),
    (0x8007FCE0, "w", "LES"), (0x8007FCE8, "w", "TOUCHES"), (0x8007FCF8, "w", "REGLAGE"),
    (0x8007FD08, "w", "G-CON"),
    (0x8007FD10, "w", "ECRAN"), (0x8007FEB0, "w", "OPTIONS"), (0x8007F874, "n", "HORIZONTAL"),
    (0x8007F880, "n", "VERTICAL"), (0x8007F888, "n", "DEFAUT"),
    (0x8007FD8C, "n", "STEREO"), (0x8007FEF4, "n", "TYPE A"), (0x8007FEFB, "n", "TYPE B"),
    (0x8007FF02, "n", "TYPE C"), (0x800CC474, "w", " OK"), (0x8007F868, "w", " OK"),
    (0x8007D8EC, "x", "fa2e002d00310025003000300021002efe"),
    (0x8007F8A0, "g", "Sélectionnez avec A ou B, validez en\npressant la gâchette. Pressez A et B\nsimultanément pour finir le réglage."),
    (0x8007F920, "g", "Sélectionnez avec A ou B, validez en\npressant la gâchette. Pressez A et B\nsimultanément pour annuler."),
    (0x8007F9A0, "g", "Sélectionnez avec A ou B, validez en\npressant la gâchette. Pressez A et B\nsimultanément pour finir le réglage."),
    (0x8007FA20, "g", "Sélectionnez un type de commandes\navec A ou B. Pressez A et B\nsimultanément pour finir le réglage."),
    (0x8007FA8C, "g", "Le viseur apparaît-il\nà l'endroit visé ?"),
    (0x8007FAB8, "g", "Vérifiez que le G-Con 45 est bien\nbranché, puis pointez-le vers\nl'écran."),
    (0x8007FB0C, "g", "Tirez sur la croix pour régler le\npistolet. Pressez A et B\nsimultanément pour finir le réglage."),
    (0x8007FB84, "g", "Tirez de nouveau sur la croix pour\naffiner le réglage. Pressez A et B\nsimultanément pour finir le réglage."),
    (0x8007FC04, "g", "Visez la croix au centre de l'écran\net pressez la gâchette."),
    (0x8007FC44, "g", "Sélectionnez avec A ou B, validez en\npressant la gâchette. Pressez A et B\nsimultanément pour quitter."),
]


def decode(b, at, end):
    """Codes from `at` to the end code (or `end`) as RESPeCt's text tags."""
    out, k = [], at
    while k + 1 < end:
        c = struct.unpack_from("<H", b, k)[0]
        nxt = struct.unpack_from("<H", b, k + 2)[0] if k + 3 < end else 0xFFFF
        if c == 0xFFFF:
            return "".join(out)
        if c == 0xFFFE:
            out.append("{n}" if nxt == 0xFFFF else "\n")
        elif c == 0 and nxt in (0xFFFE, 0xFFFF):
            out.append("{sp}")
        elif c < len(GLYPHS):
            out.append(GLYPHS[c])
        elif c < 0x8000:
            out.append("{g%u}" % c)
        elif c == 0xFF00:
            out.append("{more}")
        elif c == 0xFF01:
            out.append("{more2}")
        elif c == 0xFE00:
            out.append("{stop}")
        elif c >> 8 == 0xFE:
            out.append("{wait %u}" % (c & 0xFF))
        elif c >> 8 == 0xFC:
            out.append("{color %u}" % (c & 0xFF))
        elif c >> 8 == 0xFB:
            out.append("{speed %u}" % (c & 0xFF))
        elif 0xFD00 <= c <= 0xFD02:
            out.append("{%s}" % ("choice1", "choice2", "choiced")[c - 0xFD00])
        else:
            out.append("{x%04X}" % c)
        k += 2
    return "".join(out) + "{noend}"


def rooms(test, env):
    """text/ROOMS.txt: each block's messages (its text part, part 5)."""
    nsec = len(env) // 2048
    blocks = []
    for i in range(1023):
        v = struct.unpack_from("<I", test, FR_ROOMENV_TABLE + 4 * i)[0]
        blocks.append(v)
        if i and v == nsec:
            break
    lines = ["# The rooms' messages, from the French disc's ROOMENV.DAT (block = stage * 30 + room)."]
    for b in range(len(blocks) - 1):
        at, ln = blocks[b] * 2048, (blocks[b + 1] - blocks[b]) * 2048
        if ln < 28 or struct.unpack_from("<I", env, at)[0] != 6:
            continue
        a, e = struct.unpack_from("<II", env, at + 4 + 16)
        if a < 28 or e < a or e > ln or e - a < 4:
            continue
        part, pl = at + a, e - a
        cnt = struct.unpack_from("<H", env, part)[0]
        if not 0 < cnt <= 255 or 4 + 4 * cnt > pl:
            continue
        offs = [struct.unpack_from("<h", env, part + 4 + 4 * k)[0] // 2 * 2 for k in range(cnt)]
        for x, o in enumerate(offs):
            end = min([ok for ok in offs if o < ok < pl] + [pl])
            text = decode(env, part + o, part + end) if o <= pl else ""
            lines.append("@%d.%d\n%s" % (b, x, text))
    return "\n".join(lines) + "\n"


def names(test):
    """text/GAME.txt: the item names, in the USA entries' order."""
    lines = ["# Item names, from the French disc's TEST.BIN, in the USA order."]
    for entry, slot in ENTRY_SLOT.items():
        p = struct.unpack_from("<I", test, FR_NAME_PTRS + 4 * slot)[0] - PAL_TEST_BASE
        lines.append("@%d\n%s" % (entry, decode(test, p, len(test)) if 0 <= p < len(test) else ""))
    return "\n".join(lines) + "\n"



UI = """# The inventory's labels, in RESPeCt's own French.
@RETURN
{color 2}Retour{color 0}
@NO_ITEM
VIDE
@FULLY_LOADED
Déjà chargée.
"""


def encode(text):
    """RESPeCt's text tags to 16-bit codes, the end code included."""
    out, i = [], 0
    while i < len(text):
        if text.startswith("{color ", i):
            e = text.index("}", i)
            out.append(0xFC00 | int(text[i + 7:e]))
            i = e + 1
        else:
            out.append(GLYPHS.index(text[i]))
            i += 1
    return struct.pack("<%dH" % (len(out) + 1), *out, 0xFFFF)


def lz_unpack(s, at):
    """The game's packing (as KERNEL's unpacker): a u32 size, then flag
    bytes, each bit a byte as it is (1) or a u16 back-reference (0):
    distance in the high 11 bits, length - 3 in the low 5."""
    size = struct.unpack_from("<I", s, at)[0]
    d = bytearray()
    i, flags = at + 4, 0
    while len(d) < size:
        if not flags & 0x100:
            flags = s[i] | 0xFF00
            i += 1
        if flags & 1:
            d.append(s[i])
            i += 1
        else:
            w = s[i] | s[i + 1] << 8
            i += 2
            dist, n = w >> 5, (w & 31) + 3
            for _ in range(n):
                if len(d) < size:
                    d.append(d[-dist] if dist <= len(d) else 0)
        flags >>= 1
    return bytes(d)


def screens(files):
    """text/SCREENS.txt: @USA address, then the bytes the game reads."""
    lines = ["# The menus' strings: @address (USA), then the bytes the game reads."]
    for name, usa, fr, kind in SCREENS_FROM_DISC:
        b, o = files[name], fr - PAL_TEST_BASE   # (SCORE and TITLE load where TEST does)
        if kind == "t":
            e = b.index(b"\xff", o) + 1
        else:
            e = o
            while struct.unpack_from("<H", b, e)[0] != 0xFFFF:
                e += 2
            e += 2
        lines += ["@%08X" % usa, b[o:e].hex()]
    def wide(b, o):
        e = o
        while struct.unpack_from("<H", b, e)[0] != 0xFFFF:
            e += 2
        return b[o:e + 2].hex()
    conpau = files["CONPAU_E"]
    lines += ["@%08X" % USA_FILE_HEADER, wide(conpau, FR_FILE_HEADER - FR_CONPAU_E_BASE)]
    for k, usa in enumerate(USA_FILE_NAMES):
        at = struct.unpack_from("<I", conpau, FR_FILE_NAMES - FR_CONPAU_E_BASE + 4 * k)[0]
        if at >= FR_CONPAU_E_BASE:
            lines += ["@%08X" % usa, wide(conpau, at - FR_CONPAU_E_BASE)]
        else:
            lines += ["@%08X" % usa, wide(files["TEST.BIN"], at - PAL_TEST_BASE)]
    for usa, kind, text in SCREENS_OWN:
        if kind == "b":
            codes = b"\x00\x00\xff\xff"
        elif kind == "n":
            codes = bytes(ord(c) - 0x20 for c in text) + b"\xff"
        elif kind == "x":
            codes = bytes.fromhex(text) + b"\xff"
        elif kind == "g":
            codes = b"\xf8\x0d" + bytes(0xFE if c == "\n" else GLYPHS.index(c) + 0x10 for c in text) + b"\xff"
        else:
            codes = encode(text)
        lines += ["@%08X" % usa, codes.hex()]
    return "\n".join(lines) + "\n"


def write(path, data):
    os.makedirs(os.path.dirname(path), exist_ok=True)
    with open(path, "wb") as f:
        f.write(data)


def main():
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    disc, out = Disc(sys.argv[1]), sys.argv[2]
    if "SLES_027.44" not in disc.files:
        sys.exit("That isn't the French disc (SLES-02744).")
    for name, as_name in DATA_FILES.items():
        write(os.path.join(out, as_name), disc.read(name))
    for name in MOVIES:
        lba, size = disc.files[name]
        disc.f.seek(lba * 2352)
        write(os.path.join(out, name), disc.f.read((size + 2047) // 2048 * 2352))
    test = disc.read("TEST.BIN")
    write(os.path.join(out, "text", "ROOMS.txt"), rooms(test, disc.read("ROOMENV.DAT")).encode("utf-8"))
    write(os.path.join(out, "text", "GAME.txt"), names(test).encode("utf-8"))
    files = {"TEST.BIN": test, "SCORE.BIN": disc.read("SCORE.BIN"), "TITLE.BIN": disc.read("TITLE.BIN"),
             "CONPAU_E": lz_unpack(disc.read("STAGPROG.BIN"), CONPAU_E_PACKED)}
    write(os.path.join(out, "text", "SCREENS.txt"), screens(files).encode("utf-8"))
    write(os.path.join(out, "text", "UI.txt"), UI.encode("utf-8"))
    write(os.path.join(out, "text", "LANGUAGE.txt"),
          b"# Show the French pictures the disc has: the story before a new game, the title and option menus, the files and YOU DIED.\nfrench\n")
    print("French mod written to", out)


if __name__ == "__main__":
    main()
