"""Compare exact distribution images in memory. Does not connect to a device."""
from pathlib import Path
import sys
sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'dev'))
from image import firmware, sha, BASE

TARGET = '7c3f4d19e7754ccf3df75468baccfb4ea2ce0aa582e1acd6675e3d70b2a76a29'
MODULES = ((0x140000, 0x12d0000, b'root'), (0x14a0000, 0x16a0000, b'www'),
           (0x1ff0000, 0x2000000, b'ast2400e'))

def verify(stock, new):
    if sha(stock) != BASE or sha(new) != TARGET:
        raise SystemExit('Unexpected stock or RC13 digest. Stop.')
    firmware(stock)
    firmware(new)
    rebuilt = bytearray(stock)
    for start, end, name in MODULES:
        for image in (stock, new):
            if (image[start+24:start+32].rstrip(b'\0') != name or
                    int.from_bytes(image[start+12:start+16], 'little') != end-start):
                raise SystemExit('Section layout does not match')
        if stock[start:end] == new[start:end]:
            raise SystemExit('Unexpected identical section')
        rebuilt[start:end] = new[start:end]
    if rebuilt != new:
        raise SystemExit('Extra differences outside the three sections')
    print('PASS stock + root + www + ast2400e = RC13, byte for byte (offline only)')

if __name__ == '__main__':
    if len(sys.argv) != 3:
        raise SystemExit('usage: python3 verify/sections.py stock.ima RC13.ima')
    verify(*(Path(p).read_bytes() for p in sys.argv[1:]))
