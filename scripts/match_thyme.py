"""Measures what percentage of Thyme (1.04) addresses still point to a valid
function in another binary (e.g. the Steam Game.dat).

Usage: python scripts/match_thyme.py <exe> <setuphooks_zh.cpp> [n]
"""
import re
import sys

from capstone import Cs, CS_ARCH_X86, CS_MODE_32

from pe import PE


def plausible_start(code):
    # Typical MSVC x86 prologues.
    pats = (
        b'\x55\x8b\xec',              # push ebp; mov ebp,esp
        b'\x53\x56',                  # push ebx; push esi
        b'\x56\x57',                  # push esi; push edi
        b'\x8b\xff\x55\x8b\xec',      # mov edi,edi; push ebp; mov ebp,esp
        b'\x83\xec',                  # sub esp,imm8
        b'\x81\xec',                  # sub esp,imm32
        b'\x57',                      # push edi
        b'\x56',                      # push esi
        b'\x53',                      # push ebx
    )
    return code.startswith(pats)


def main():
    exe = sys.argv[1]
    hooks = sys.argv[2]
    n = int(sys.argv[3]) if len(sys.argv) > 3 else 300

    text = open(hooks, encoding='utf-8', errors='replace').read()
    addrs = []
    seen = set()
    for m in re.finditer(r'0x00([0-9A-Fa-f]{6})', text):
        a = int(m.group(1), 16)
        if 0x401000 <= a < 0x800000 and a not in seen:
            seen.add(a)
            addrs.append(a)
    addrs = addrs[:n]

    pe = PE(exe)
    md = Cs(CS_ARCH_X86, CS_MODE_32)
    starts = valid = 0
    for a in addrs:
        code = pe.read(a, 256)
        if not code:
            continue
        starts += plausible_start(code)
        ok = True
        for i, ins in enumerate(md.disasm(code, a)):
            if ins.mnemonic == 'invalid':
                ok = False
                break
            if ins.mnemonic == 'ret':
                break
            if i > 120:
                ok = False
                break
        valid += ok

    print('direcciones probadas: %d' % len(addrs))
    print('prologo plausible:    %d (%.1f%%)' % (starts, 100.0 * starts / max(1, len(addrs))))
    print('valid flow until ret: %d (%.1f%%)' % (valid, 100.0 * valid / max(1, len(addrs))))


if __name__ == '__main__':
    main()
