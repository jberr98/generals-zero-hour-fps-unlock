"""Recursive x86 function disassembly (follows direct branches).

Usage: python scripts/func_disasm.py <exe> <va-hex> [max-instr]
"""
import sys

from capstone import Cs, CS_ARCH_X86, CS_MODE_32

from pe import PE


def disasm_function(pe, entry, max_instr=20000):
    md = Cs(CS_ARCH_X86, CS_MODE_32)
    md.detail = True
    text = next(s for s in pe.sections if s['name'] == '.text')
    lo = pe.image_base + text['va']
    hi = lo + text['rsz']

    instrs = {}
    blocks = [entry]
    seen_blocks = set()

    while blocks and len(instrs) < max_instr:
        addr = blocks.pop()
        if addr in seen_blocks or not (lo <= addr < hi):
            continue
        seen_blocks.add(addr)

        code = pe.read(addr, 4096)
        if not code:
            continue

        for ins in md.disasm(code, addr):
            if ins.address in instrs:
                break
            instrs[ins.address] = ins

            m = ins.mnemonic
            if m.startswith('ret'):
                break
            if m == 'jmp':
                if ins.operands and ins.operands[0].type == 2:  # IMM
                    blocks.append(ins.operands[0].imm)
                break
            if m.startswith('j') and ins.operands and ins.operands[0].type == 2:
                blocks.append(ins.operands[0].imm)
                continue
            if m == 'int3':
                break
            if len(instrs) >= max_instr:
                break

    return [instrs[a] for a in sorted(instrs)]


def main():
    path = sys.argv[1]
    entry = int(sys.argv[2], 16)
    max_instr = int(sys.argv[3]) if len(sys.argv) > 3 else 20000

    pe = PE(path)
    for ins in disasm_function(pe, entry, max_instr):
        print('%08x  %-24s %s %s' % (ins.address, ins.bytes.hex(), ins.mnemonic, ins.op_str))


if __name__ == '__main__':
    main()
