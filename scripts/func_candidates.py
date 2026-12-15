"""Lists candidate functions in a VA range (and optionally matches a hex pattern).

Usage: python scripts/func_candidates.py <exe> <start-va> <end-va> [opcode-hex]
"""
import re
import struct
import sys

from capstone import Cs, CS_ARCH_X86, CS_MODE_32

from pe import PE


def main():
    path = sys.argv[1]
    start = int(sys.argv[2], 16)
    end = int(sys.argv[3], 16)
    pat = sys.argv[4] if len(sys.argv) > 4 else None

    pe = PE(path)
    text = next(s for s in pe.sections if s['name'] == '.text')
    lo = pe.image_base + text['va']
    hi = lo + text['rsz']
    code = pe.data[text['ptr']:text['ptr'] + text['rsz']]

    # candidatos: destinos de call directo en el rango + primer byte tras padding
    entries = set()
    for i in range(len(code) - 5):
        if code[i] == 0xE8:
            rel = struct.unpack_from('<i', code, i + 1)[0]
            target = lo + i + 5 + rel
            if start <= target < end:
                entries.add(target)
        # primer byte tras ret seguido de nop/cc
        if code[i] in (0xC3, 0xC2) and i + 2 < len(code):
            j = i + (1 if code[i] == 0xC3 else 3)
            while j < len(code) and code[j] in (0x90, 0xCC):
                j += 1
            if start <= lo + j < end:
                entries.add(lo + j)

    md = Cs(CS_ARCH_X86, CS_MODE_32)
    for e in sorted(entries):
        off = e - lo
        chunk = code[off:off + 320]
        if pat:
            rx = bytes.fromhex(pat)
            if rx not in chunk:
                continue
        insns = []
        for ins in md.disasm(chunk, e):
            insns.append(ins)
            if ins.mnemonic.startswith('ret') or len(insns) > 60:
                break
        calls = [('%08x' % i.address, i.op_str) for i in insns if i.mnemonic == 'call']
        has88 = '0x88' in ' '.join(i.op_str for i in insns)
        print('%08x len=%d has88=%s calls=%s' % (e, len(insns), has88,
              ','.join(c[1] for c in calls[:10])))


if __name__ == '__main__':
    main()
