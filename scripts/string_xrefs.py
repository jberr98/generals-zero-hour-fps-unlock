"""Finds an ASCII string in a PE32 and the instructions referencing its VA.

Usage: python scripts/string_xrefs.py <exe> "text"
"""
import struct
import sys

from capstone import Cs, CS_ARCH_X86, CS_MODE_32

from pe import PE


def main():
    path = sys.argv[1]
    needle = sys.argv[2].encode('latin1')
    pe = PE(path)
    data = pe.data

    string_vas = set()
    off = data.find(needle)
    while off != -1:
        va = pe.off2va(off)
        if va:
            string_vas.add(va)
        off = data.find(needle, off + 1)

    if not string_vas:
        print('string no encontrado')
        return 1

    print('string en VA:', ', '.join(hex(v) for v in sorted(string_vas)))

    text = next(s for s in pe.sections if s['name'] == '.text')
    code = data[text['ptr']:text['ptr'] + text['rsz']]
    code_va = pe.image_base + text['va']

    md = Cs(CS_ARCH_X86, CS_MODE_32)
    for va in sorted(string_vas):
        pat = struct.pack('<I', va)
        refs = []
        p = code.find(pat)
        while p != -1:
            # only references as an aligned 4-byte immediate
            if p % 1 == 0:
                refs.append(code_va + p)
            p = code.find(pat, p + 1)
        for ref in refs:
            print('\nreferencia en 0x%08x' % ref)
            start = ref - 48
            chunk = pe.read(start, 96)
            for ins in md.disasm(chunk, start):
                mark = '  <== ' if ins.address <= ref < ins.address + ins.size else '      '
                print('%s%08x  %-20s %s %s' % (mark, ins.address, ins.bytes.hex(),
                                              ins.mnemonic, ins.op_str))
                if ins.address > ref + 24:
                    break
    return 0


if __name__ == '__main__':
    raise SystemExit(main())
