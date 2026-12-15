import struct
from pe import PE
pe = PE(r'reference\Game.dat')
text = next(s for s in pe.sections if s['name']=='.text')
code = pe.data[text['ptr']:text['ptr']+text['rsz']]
base = pe.image_base + text['va']
pats = [b'\x8b\x41\x88\x85\xc0\x74', b'\x8b\x81\x88\x00\x00\x00\x85\xc0', b'\x8b\x41\x88\x85\xc0']
seen=set()
for pat in pats:
    p = code.find(pat)
    while p != -1:
        va = base + p
        if va not in seen:
            seen.add(va)
            print(hex(va), code[p:p+24].hex())
        p = code.find(pat, p+1)
