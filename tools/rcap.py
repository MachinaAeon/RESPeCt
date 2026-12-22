#!/usr/bin/env python3
"""Read a capture (port/src/capture.c, F8 in a capture build).

usage: rcap.py FILE              what's in it
       rcap.py FILE --out DIR    its pictures as PNGs, prims.npy, ram.bin, vram.bin
"""
import os, struct, sys

PRIM = [('frame', '<u4'), ('obj', '<u4'), ('x', '<f4', 3), ('y', '<f4', 3), ('z', '<f4', 3), ('u', 'u1', 3), ('v', 'u1', 3),
        ('how', 'u1', 3), ('kind', 'u1'), ('tx', '<u2'), ('ty', '<u2'), ('cx', '<u2'), ('cy', '<u2'), ('depth', 'u1'), ('flags', 'u1'),
        ('zt', 'u1'), ('pad', 'u1'), ('w', '<u2'), ('h', '<u2'), ('pad2', '<u2')]


def read(path):
    import numpy as np
    d = open(path, 'rb').read()
    assert d[:6] == b'RCAP1\n', 'not a capture'
    out = {'info': '', 'pics': [], 'prims': [], 'ram': None, 'vram': None}
    at, head = 6, None
    while at + 8 <= len(d):
        tag, n = d[at:at + 4], struct.unpack_from('<I', d, at + 4)[0]
        raw = d[at + 8:at + 8 + n]
        at += 8 + n
        if tag == b'INFO': out['info'] = raw.decode()
        elif tag == b'PHED': head = struct.unpack('<Iiif', raw)
        elif tag == b'PICT':
            f, w, h, s = head
            p = np.frombuffer(raw, '<u2').reshape(h, w)
            out['pics'].append((f, s, np.dstack([(p >> 11) << 3, (p >> 5 & 63) << 2, (p & 31) << 3]).astype('u1')))
        elif tag == b'PRIM': out['prims'].append(np.frombuffer(raw, np.dtype(PRIM)))
        elif tag == b'RAM ': out['ram'] = raw
        elif tag == b'VRAM': out['vram'] = raw
    out['prims'] = np.concatenate(out['prims']) if out['prims'] else np.zeros(0, np.dtype(PRIM))
    return out


if __name__ == '__main__':
    c = read(sys.argv[1])
    print(c['info'])
    p = c['prims']
    print(len(c['pics']), 'pictures, frames', *([c['pics'][0][0], 'to', c['pics'][-1][0]] if c['pics'] else []))
    print(len(p), 'polygons and rectangles, frames', *([p['frame'][0], 'to', p['frame'][-1]] if len(p) else []),
          '| cut at the near plane:', int((p['flags'] & 8 > 0).sum()))
    if '--out' in sys.argv:
        import numpy as np
        from PIL import Image
        o = sys.argv[sys.argv.index('--out') + 1]
        os.makedirs(o, exist_ok=True)
        for i, (f, s, im) in enumerate(c['pics']): Image.fromarray(im).save(f'{o}/p{i:03d}_f{f}.png')
        np.save(o + '/prims.npy', p)
        for k in ('ram', 'vram'):
            if c[k]: open(f'{o}/{k}.bin', 'wb').write(c[k])
