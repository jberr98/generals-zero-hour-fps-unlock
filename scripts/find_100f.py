import struct
from pe import PE
pe = PE(r'reference\Game.dat')
text = next(s for s in pe.sections if s['name']=='.text')
code = pe.data[text['ptr']:text['ptr']+text['rsz']]
base = pe.image_base + text['va']
# CONSTRUCTION_COMPLETE = 100.0f = 0x42c80000; o tal vez 101.0f
for val,name in ((0x42c80000,'100.0f'),(0x42ca0000,'101.0f')):
    pat = struct.pack('<I', val)
    hits=[]
    p = code.find(pat)
    while p != -1:
        hits.append(base+p); p = code.find(pat, p+1)
    print(name, len(hits), [hex(h) for h in hits[:25]])
