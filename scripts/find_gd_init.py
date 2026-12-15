import struct
from pe import PE
pe = PE(r'reference\Game.dat')
rdata = next(s for s in pe.sections if s['name']=='.rdata')
blob = pe.data[rdata['ptr']:rdata['ptr']+rdata['rsz']]
base = pe.image_base + rdata['va']
for name, f in (('0.1f', 0.1), ('1.0f', 1.0)):
    val = struct.pack('<f', f)
    hits=[]; p = blob.find(val)
    while p != -1:
        hits.append(base+p); p = blob.find(val, p+1)
    print(name, [hex(h) for h in hits])
    for h in hits[:40]:
        refs=[]; q = pe.data.find(struct.pack('<I', h))
        while q != -1:
            a = pe.off2va(q)
            if a and a < 0x900000: refs.append(a)
            q = pe.data.find(struct.pack('<I', h), q+1)
        gd = [r for r in refs if b'\xbc\x81\xa3\x00' in pe.data[max(0, pe.va2off(r)-60): pe.va2off(r)+60]]
        if gd:
            print('  ', hex(h), 'refs con GlobalData:', [hex(x) for x in gd[:8]], 'total refs', len(refs))
