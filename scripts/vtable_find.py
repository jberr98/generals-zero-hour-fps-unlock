"""Given a known method VA, finds its vtable slot in .rdata and dumps neighbors.

Usage: python scripts/vtable_find.py <exe> <va-method> [slots-around]
"""
import struct
import sys

from pe import PE


def main():
    path = sys.argv[1]
    method = int(sys.argv[2], 16)
    around = int(sys.argv[3]) if len(sys.argv) > 3 else 12

    pe = PE(path)
    rdata = next(s for s in pe.sections if s['name'] == '.rdata')
    blob = pe.data[rdata['ptr']:rdata['ptr'] + rdata['rsz']]
    base = pe.image_base + rdata['va']
    needle = struct.pack('<I', method)

    hits = []
    off = blob.find(needle)
    while off != -1:
        if off % 4 == 0:
            hits.append(off)
        off = blob.find(needle, off + 1)

    if not hits:
        print('method not found in .rdata')
        return 1

    for off in hits:
        slot = off // 4
        print('\nvtable candidata en 0x%08x (slot %d)' % (base + off - slot * 4, slot))
        start = max(0, (slot - around) * 4)
        end = min(len(blob), (slot + around + 1) * 4)
        for i in range(start // 4, end // 4):
            v = struct.unpack_from('<I', blob, i * 4)[0]
            section = next((s['name'] for s in pe.sections
                            if s['va'] <= v - pe.image_base < s['va'] + max(s['vsz'], s['rsz'])), '?')
            mark = ' <==' if i == slot else ''
            print('  [%3d] +0x%02x  0x%08x  %s%s' % (i, i * 4, v, section, mark))
    return 0


if __name__ == '__main__':
    raise SystemExit(main())
