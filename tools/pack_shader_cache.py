"""Build a read-only snapshot of translated shader pairs. Run with the game closed."""
import argparse
import hashlib
import os
from pathlib import Path
import re
import struct
import tempfile

MAGIC = b'XCXOUT01'
HEADER = struct.Struct('<8sII')
ENTRY = struct.Struct('<32sQII')
STRIDE = ENTRY.size + 32
LIMIT = 16 << 20
NAME = 'shader-outputs.pack'


def pack(folder):
    dest = folder / NAME
    if dest.is_symlink():
        raise ValueError(f'{dest} is a symbolic link')
    if dest.exists():
        with dest.open('rb') as old:
            if old.read(8) != MAGIC:
                raise ValueError(f'{dest} is not an XCX output pack')
    pairs = []
    for code in sorted(folder.glob('*.spv')):
        if not re.fullmatch('[0-9a-f]{64}', code.stem):
            continue
        text = code.with_suffix('.res.json')
        if code.is_symlink() or text.is_symlink() or not code.is_file() or not text.is_file():
            continue
        a, b = code.stat().st_size, text.stat().st_size
        if a >= 20 and a % 4 == 0 and b and a + b <= LIMIT:
            pairs.append((code, text, a, b))
    if not 0 < len(pairs) <= 524288:
        raise ValueError(f'{len(pairs)} usable pairs in {folder}, expected 1 to 524288')
    # Reserve the sorted index, then stream one pair at a time. Replace only once every record is complete.
    tmp = tempfile.NamedTemporaryFile(dir=folder, delete=False)
    try:
        with tmp:
            tmp.write(HEADER.pack(MAGIC, len(pairs), STRIDE))
            tmp.seek(HEADER.size + STRIDE * len(pairs))
            index = bytearray()
            for code, text, a, b in pairs:
                record = ENTRY.pack(bytes.fromhex(code.stem), tmp.tell(), a, b)
                check = hashlib.sha256(record)
                for path, size in ((code, a), (text, b)):
                    with path.open('rb') as src:
                        data = src.read(size + 1)
                    if len(data) != size:
                        raise ValueError(f'{path} changed size while packing')
                    tmp.write(data)
                    check.update(data)
                index.extend(record)
                index.extend(check.digest())
            tmp.seek(HEADER.size)
            tmp.write(index)
        os.replace(tmp.name, dest)
    finally:
        Path(tmp.name).unlink(missing_ok=True)
    return len(pairs)


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('folder', type=Path, help='the shader-cache folder')
    args = parser.parse_args()
    try:
        print(f'{pack(args.folder)} pairs in {args.folder / NAME}. Loose files kept.')
    except (OSError, ValueError) as error:
        parser.error(str(error))
