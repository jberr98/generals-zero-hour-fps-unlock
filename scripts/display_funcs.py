from capstone import Cs, CS_ARCH_X86, CS_MODE_32
from pe import PE
pe = PE(r'reference\Game.dat')
md = Cs(CS_ARCH_X86, CS_MODE_32); md.detail = True
# list possible functions in 0x421500-0x422000 with their calls
import re
text = next(s for s in pe.sections if s['name']=='.text')
code = pe.data[text['ptr']:text['ptr']+text['rsz']]
base = pe.image_base + text['va']
# candidatos: direcciones tras ret+padding en el rango
entries=[]
for i in range(0x421300-base, 0x422100-base):
    if i>0 and code[i-1] in (0x90, 0xcc, 0xc3) and code[i] not in (0x90, 0xcc):
        # inicio tras padding
        prev=code[i-1]
        if prev in (0x90,0xcc) and i>1 and code[i-2] in (0x90,0xcc,0xc3):
            entries.append(base+i)
for e in sorted(set(entries)):
    ins=list(md.disasm(code[e-base:e-base+80], e))
    calls=[x.op_str for x in ins if x.mnemonic=='call'][:4]
    print(hex(e), 'calls=', calls)
