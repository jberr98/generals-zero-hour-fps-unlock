import struct
from pe import PE
pe = PE(r'reference\Game.dat')
rdata = next(s for s in pe.sections if s['name']=='.rdata')
blob = pe.data[rdata['ptr']:rdata['ptr']+rdata['rsz']]
base = pe.image_base + rdata['va']
val = struct.pack('<f', 100.0)
hits=[]
p = blob.find(val)
while p != -1:
    hits.append(base+p); p = blob.find(val, p+1)
print('100.0f constants in .rdata:', [hex(h) for h in hits])
for h in hits:
    refs=[]
    pat = struct.pack('<I', h)
    q = pe.data.find(pat)
    while q != -1:
        a = pe.off2va(q)
        if a: refs.append(a)
        q = pe.data.find(pat, q+1)
    if refs:
        print(' ', hex(h), '->', [hex(r) for r in refs[:10]])
