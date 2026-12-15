import struct
from pe import PE
pe = PE(r'reference\Game.dat')
rdata = next(s for s in pe.sections if s['name']=='.rdata')
blob = pe.data[rdata['ptr']:rdata['ptr']+rdata['rsz']]
base = pe.image_base + rdata['va']
for f in (33.333332, 33.33333, 33.333336):
    val = struct.pack('<f', f)
    p = blob.find(val)
    hits=[]
    while p != -1:
        hits.append(base+p); p = blob.find(val, p+1)
    print(f, [hex(h) for h in hits][:6])
    for h in hits[:6]:
        refs=[]; q = pe.data.find(struct.pack('<I', h))
        while q != -1:
            a = pe.off2va(q)
            if a and a < 0x900000: refs.append(a)
            q = pe.data.find(struct.pack('<I', h), q+1)
        print('  refs:', [hex(r) for r in refs[:12]])
