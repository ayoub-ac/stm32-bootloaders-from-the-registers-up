#!/usr/bin/env python3
"""mkimage.py - wrap an application binary in the image header the
bootloader checks (code/lib/image.h).

    python3 tools/mkimage.py BIN SLOT VERSION OUT

BIN is objcopy's output for the ELF linked for SLOT (a or b). The
image is the 32-byte header, 0xFF up to MAP_HEADER_SIZE, then the
binary padded with 0xFF to a multiple of 8 bytes: flash is written
in double words. Addresses come from code/lib/layout.h.
"""
import os
import re
import struct
import sys
import zlib

LAYOUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..',
                      'code', 'lib', 'layout.h')
MAGIC = 0x474D4942          # "BIMG" in memory order


def layout():
    text = open(LAYOUT, encoding='utf-8').read()
    return {m.group(1): int(m.group(2), 0) for m in
            re.finditer(r'#define\s+(MAP_\w+)\s+(0x[0-9A-Fa-f]+|\d+)', text)}


def make(binary, slot, version):
    m = layout()
    vectors = m['MAP_SLOT_' + slot.upper()] + m['MAP_HEADER_SIZE']
    body = binary + b'\xff' * (-len(binary) % 8)
    if len(body) > m['MAP_SLOT_SIZE'] - m['MAP_HEADER_SIZE']:
        raise SystemExit('mkimage: program too big for a slot')
    head = struct.pack('<7I', MAGIC, 1, len(body), version,
                       zlib.crc32(body), vectors, 0)
    head += struct.pack('<I', zlib.crc32(head))
    return head + b'\xff' * (m['MAP_HEADER_SIZE'] - len(head)) + body


def main():
    src, slot, version, out = sys.argv[1:5]
    image = make(open(src, 'rb').read(), slot, int(version))
    open(out, 'wb').write(image)
    print('mkimage: %s, %d bytes, version %s, slot %s' %
          (os.path.basename(out), len(image), version, slot.upper()))


if __name__ == '__main__':
    main()
