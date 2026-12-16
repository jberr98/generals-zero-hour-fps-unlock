"""Disassembles at a concrete virtual address of a PE32.

Usage: python scripts/disasm_at.py <exe> <va-hex> [n-instr]
"""
import sys

from capstone import Cs, CS_ARCH_X86, CS_MODE_32

from pe import PE


def main():
    path = sys.argv[1]
    va = int(sys.argv[2], 16)
    count = int(sys.argv[3]) if len(sys.argv) > 3 else 40

    pe = PE(path)
    code = pe.read(va, 512)
    if not code:
        print('VA outside the binary')
        return 1

    md = Cs(CS_ARCH_X86, CS_MODE_32)
    for i, ins in enumerate(md.disasm(code, va)):
        print('%08x  %-24s %s %s' % (ins.address, ins.bytes.hex(), ins.mnemonic, ins.op_str))
        if i + 1 >= count:
            break
    return 0


if __name__ == '__main__':
    raise SystemExit(main())
