"""Finds functions with a loop and virtual calls (candidate for Drawable::draw)."""
import struct
import sys

from capstone import Cs, CS_ARCH_X86, CS_MODE_32

from pe import PE


def main():
    path = sys.argv[1]
    start = int(sys.argv[2], 16)
    end = int(sys.argv[3], 16)
    pe = PE(path)
    text = next(s for s in pe.sections if s['name'] == '.text')
    lo = pe.image_base + text['va']
    code = pe.data[text['ptr']:text['ptr'] + text['rsz']]

    entries = set()
    for i in range(len(code) - 5):
        if code[i] == 0xE8:
            rel = struct.unpack_from('<i', code, i + 1)[0]
            t = lo + i + 5 + rel
            if start <= t < end:
                entries.add(t)
        if code[i] in (0xC3, 0xC2) and i + 3 < len(code):
            j = i + (1 if code[i] == 0xC3 else 3)
            while j < len(code) and code[j] in (0x90, 0xCC):
                j += 1
            if start <= lo + j < end:
                entries.add(lo + j)

    md = Cs(CS_ARCH_X86, CS_MODE_32)
    for e in sorted(entries):
        chunk = code[e - lo:e - lo + 2500]
        insns = []
        for ins in md.disasm(chunk, e):
            insns.append(ins)
            if ins.mnemonic.startswith('ret'):
                break
            if len(insns) > 500:
                break
        if not insns or not insns[0].mnemonic.startswith(('push', 'sub', 'mov', 'xor', 'test', 'cmp')):
            continue
        has_loop = False
        vcalls = 0
        has88 = False
        for ins in insns:
            if ins.op_str.startswith('0x') and ins.mnemonic.startswith('j'):
                try:
                    t = int(ins.op_str, 16)
                    if t < ins.address:
                        has_loop = True
                except ValueError:
                    pass
            if ins.mnemonic == 'call' and '[' in ins.op_str:
                vcalls += 1
            if '0x88' in ins.op_str:
                has88 = True
        if has_loop and vcalls >= 2 and has88 and len(insns) > 30:
            print('%08x insns=%d loops=%s vcalls=%d has88=%s first=%s %s' % (
                e, len(insns), has_loop, vcalls, has88, insns[0].mnemonic, insns[0].op_str))


if __name__ == '__main__':
    main()
