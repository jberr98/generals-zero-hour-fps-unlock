import struct
from pe import PE
pe = PE(r'reference\Game.dat')
text = next(s for s in pe.sections if s['name']=='.text')
code = pe.data[text['ptr']:text['ptr']+text['rsz']]
base = pe.image_base + text['va']
for target in (0xa71d9c, 0xa71da0):
    pat = b'\xa1' + struct.pack('<I', target)
    p = code.find(pat)
    hits=[]
    while p != -1:
        hits.append(base+p)
        p = code.find(pat, p+1)
    print(hex(target), [hex(h) for h in hits[:12]])
