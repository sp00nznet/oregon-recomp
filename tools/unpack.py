#!/usr/bin/env python3
"""Copy the files of your own Oregon Trail Deluxe into game/.

    py -3 -I tools/unpack.py oregon-trail-deluxe.zip [game]

Takes a folder with the installed game, a .zip of one, or a folder holding
that zip; a zip inside the zip is opened too. The lift is of version 3.0 for DOS (MECC, 1992): any other
OREGON.EXE is refused.
"""
import io
import os
import sys
import zipfile
import zlib

# What is lifted or read by name must be the version this was made from; the rest only has to be there.
CRC = {
    'OREGON.EXE': 0xAFA516ED,
    'OREGON.GXL': 0x114D4AA6,
    'SBLASTER.COM': 0x8384848A,
    'ADLIB.COM': 0x2F780EE5,
    'IBMSND.COM': 0xAFD5B296,
    'MIDPAK.COM': 0xA07EEDCF,
    'MIDPAK.AD': 0x6C318683,
    'SBFM.ADV': 0x0B6A2202,
    'ADLIB.ADV': 0x93779685,
    'PCSPKR.ADV': 0xB35B73EE,
}
ALSO = ('PRODUCT.PF', 'OT.CNF', 'LEGENDS.LST')
WANT = set(CRC) | set(ALSO)
MAX = 16 << 20                                              # the largest file is 3.7 MB


def from_zip(f, depth=0):
    files = {}
    with zipfile.ZipFile(f) as z:
        for i in z.infolist():
            n = i.filename.upper().replace('\\', '/').split('/')[-1]
            if i.file_size > MAX:
                continue
            if n in WANT:
                files[n] = z.read(i)
            elif n.endswith('.ZIP') and depth < 2:
                files.update(from_zip(io.BytesIO(z.read(i)), depth + 1))
    return files


def from_dir(path):
    for d, _, names in os.walk(path):
        up = {n.upper(): os.path.join(d, n) for n in names}
        if 'OREGON.EXE' in up and 'OREGON.GXL' in up:
            return {n: open(p, 'rb').read() for n, p in up.items() if n in WANT}
    for n in sorted(os.listdir(path)):                      # or the zip of it, as it was downloaded
        p = os.path.join(path, n)
        if n.lower().endswith('.zip') and zipfile.is_zipfile(p):
            try:
                files = from_zip(p)
            except (zipfile.BadZipFile, RuntimeError, NotImplementedError) as e:      # damaged, or with a password
                print(f'unpack: skipping {n}: {e}')
                continue
            if 'OREGON.EXE' in files:
                return files
    return {}


def main():
    if len(sys.argv) < 2:
        sys.exit(__doc__)
    src, game = sys.argv[1], sys.argv[2] if len(sys.argv) > 2 else 'game'
    if os.path.isdir(src):
        files = from_dir(src)
    elif zipfile.is_zipfile(src):
        files = from_zip(src)
    else:
        sys.exit(f'unpack: {src} is not a folder or a zip')
    if 'OREGON.EXE' not in files:
        sys.exit(f'unpack: no OREGON.EXE in {src}: this is not The Oregon Trail Deluxe for DOS')
    for n in sorted(WANT):
        if n not in files:
            sys.exit(f'unpack: {n} is missing from {src}')
        if n in CRC and zlib.crc32(files[n]) != CRC[n]:
            sys.exit(f'unpack: this {n} is not the one of version 3.0 (MECC, 1992), which is what the lift knows')
    os.makedirs(game, exist_ok=True)
    for n, data in files.items():
        with open(os.path.join(game, n), 'wb') as f:
            f.write(data)
    print(f'unpack: {len(files)} files in {game}')


if __name__ == '__main__':
    main()
