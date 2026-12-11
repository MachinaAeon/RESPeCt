"""A language mod's files of RESPeCt's own, as a bundle a builder puts onto
the files it made from the player's disc (port/src/mods/pal_bundle.c, which
describes the format): port/res/portugues.bin (the Portuguese mod, from the
USA disc), port/res/espanol.bin (what RESPeCt adds to the Spanish builder's).

A file the mod has as the builder made it is left out; one the builder
made, or a disc's file, changed: its differences (runs of bytes); a picture
the disc has (by its picture's pixels, its first palette, colour 0
see-through in PICTURES): its differences (runs of RGBA pixels, a pixel
within a PS1 colour step of the disc's left as the disc's); any other: whole.

usage: lang_bundle.py OUT.bin DISC.bin MOD_DIR [BUILT_DIR]
  DISC.bin: the disc the builder reads (.bin, 2352-byte sectors)
  BUILT_DIR: the builder's own mod from that disc (the Spanish one)"""
import os
import struct
import sys
import zlib
import numpy as np
from PIL import Image
from pal_spanish import Disc

# the disc's files the mod changes whole, and its pictures (path in the mod: disc file)
DISC_FILES = ['OPTTIM.BIN', 'TITTIM.BIN']
PICTURES = {'FONT/FONT186.png': 'EV_OBJ.DAT', 'FONT/FONT187.png': 'EV_OBJ.DAT', 'FONT/FONT188.png': 'EV_OBJ.DAT',
            'PICTURES/AEX.DAT/000.png': 'AEX.DAT', 'PICTURES/ITEMDAT.DAT/001.png': 'ITEMDAT.DAT',
            'PICTURES/ITEMDAT.DAT/002.png': 'ITEMDAT.DAT', 'PICTURES/OBJ.DAT/031.png': 'OBJ.DAT',
            'PICTURES/TYPE_TIM.BIN/000.png': 'TYPE_TIM.BIN'}


def tims(d, clear=False):
    """(pixel data, RGBA through the first palette) for each TIM at a word of d;
    clear: colour 0 see-through (as the port extracts PICTURES; FONT opaque)"""
    p = 0
    while (p := d.find(b'\x10\x00\x00\x00', p)) >= 0:
        fl = d[p + 4] if p + 4 < len(d) else 0xFF
        if p % 4 == 0 and fl in (0, 1, 2, 8, 9) and d[p + 5:p + 8] == b'\0\0\0':
            q, row = p + 8, None
            if fl & 8:
                cl = struct.unpack_from('<I', d, q)[0]
                row, q = d[q + 12:q + cl], q + cl
            if q + 12 <= len(d):
                il, x, y, w, h = struct.unpack_from('<IHHHH', d, q)
                px = d[q + 12:q + 12 + w * 2 * h]
                if w and h and len(px) == w * 2 * h and il == 12 + w * 2 * h and (row or fl & 3 == 2):
                    yield px, rgba(px, fl & 3, row, w, h, clear)
        p += 4


def rgba(px, mode, row, w, h, clear):
    raw = np.frombuffer(px, np.uint8).reshape(h, w * 2)
    if mode == 0:
        idx = np.zeros((h, w * 4), np.uint16); idx[:, 0::2] = raw & 15; idx[:, 1::2] = raw >> 4
        c = np.frombuffer(row, '<u2')[idx]
    elif mode == 1:
        c = np.frombuffer(row, '<u2')[raw.astype(np.uint16)]
    else:
        c = raw.view('<u2').reshape(h, w)
    o = np.zeros(c.shape + (4,), np.uint8)
    o[..., 3] = np.where(c | (not clear), 255, 0)
    for k in range(3):
        v = (c >> 5 * k) & 31
        o[..., k] = v << 3 | v >> 2
    return o


def name(s):
    b = s.encode('utf-8')
    return struct.pack('<H', len(b)) + b


def runs(old, new, unit):
    """runs of the units (unit bytes each) new changes from old (as long as new; the rest of new too)"""
    n = len(new) // unit
    a = np.frombuffer(old[:n * unit].ljust(n * unit, b'\0'), np.uint8).reshape(-1, unit)
    b = np.frombuffer(new, np.uint8).reshape(-1, unit)
    diff = np.nonzero((a != b).any(1) | (np.arange(n) * unit >= len(old)))[0]
    out = []
    for i in diff:
        if out and i - out[-1][1] <= 8 // unit + 1:
            out[-1][1] = i + 1
        else:
            out.append([i, i + 1])
    return struct.pack('<I', len(out)) + b''.join(struct.pack('<II', s, e - s) + new[s * unit:e * unit] for s, e in out)


def main(out, disc_path, mod, built=None):
    disc = Disc(disc_path)
    files = {os.path.relpath(os.path.join(r, n), mod).replace(os.sep, '/'): os.path.join(r, n)
             for r, ds, ns in os.walk(mod) for n in ns}
    blob, pictures = b'', {}
    for rel in sorted(files):
        data = open(files[rel], 'rb').read()
        base = built and os.path.join(built, rel)
        if base and os.path.exists(base):
            old = open(base, 'rb').read()
            if old != data:
                blob += b'P' + name(rel) + name('mod:' + rel) + struct.pack('<I', len(data)) + runs(old, data, 1)
        elif rel in DISC_FILES and not built:
            blob += b'P' + name(rel) + name('disc:' + rel) + struct.pack('<I', len(data)) + runs(disc.read(rel), data, 1)
        elif rel in PICTURES and not built:
            src = PICTURES[rel]
            key = src, rel.startswith('PICTURES/')
            if key not in pictures:
                pictures[key] = list(tims(disc.read(src), key[1]))
            new = np.array(Image.open(files[rel]).convert('RGBA'))
            px, im = max(((px, im) for px, im in pictures[key] if im.shape == new.shape),
                         key=lambda t: (t[1][..., :3] == new[..., :3]).all(2).sum())
            near = (np.abs(new.astype(int) - im).max(2) <= 8)[..., None]   # a PS1 step at most: the disc's
            new = np.where(near, im, new)
            h, w = new.shape[:2]
            blob += (b'I' + name(rel) + name('disc:' + src) + struct.pack('<III', zlib.crc32(px), w, h)
                     + runs(im.tobytes(), new.tobytes(), 4))
        else:
            blob += b'T' + name(rel) + struct.pack('<I', len(data)) + data
    z = zlib.compress(blob, 9)
    open(out, 'wb').write(b'RBN1' + struct.pack('<I', len(blob)) + z)
    print('%s: %d files, %d bytes, %d packed' % (out, len(files), len(blob), len(z)))


def apply(bundle, disc, out):
    """the bundle put into out (as pal_bundle.c does): disc, the builder's Disc"""
    raw = open(bundle, 'rb').read()
    assert raw[:4] == b'RBN1'
    b = zlib.decompress(raw[8:])
    p = 0

    def take(n):
        nonlocal p
        p += n
        return b[p - n:p]

    def u32():
        return struct.unpack('<I', take(4))[0]

    def text():
        return take(struct.unpack('<H', take(2))[0]).decode('utf-8')

    def apply_runs(data, unit):
        for _ in range(u32()):
            s, n = u32(), u32()
            data[s * unit:(s + n) * unit] = take(n * unit)

    while p < len(b):
        kind, rel = take(1), text()
        path = os.path.join(out, rel)
        os.makedirs(os.path.dirname(path), exist_ok=True)
        if kind == b'T':
            data = take(u32())
        else:
            src = text()
            old = open(os.path.join(out, src[4:]), 'rb').read() if src.startswith('mod:') else disc.read(src[5:])
            if kind == b'P':
                size = u32()
                data = bytearray(old[:size].ljust(size, b'\0'))
                apply_runs(data, 1)
            else:
                crc, w, h = u32(), u32(), u32()
                im = next(im for px, im in tims(old, rel.startswith('PICTURES/'))
                          if zlib.crc32(px) == crc and im.shape[:2] == (h, w))
                data = bytearray(im.tobytes())
                apply_runs(data, 4)
                Image.frombytes('RGBA', (w, h), bytes(data)).save(path)
                continue
        open(path, 'wb').write(data)


if __name__ == '__main__':
    main(*sys.argv[1:5])
