import struct
from pe import PE
pe = PE(r'reference\Game.dat')
for name, val in (('0.8f', 0x3f4ccccd), ('0.001f', 0x3a83126f)):
    pat = struct.pack('<f', struct.unpack('<f', struct.pack('<I', val))[0])
    off = pe.data.find(pat)
    hits=[]
    while off != -1:
        va = pe.off2va(off)
        if va: hits.append(va)
        off = pe.data.find(pat, off+1)
    print(name, [hex(h) for h in hits[:8]])
    for h in hits[:8]:
        refs=[]
        p = pe.data.find(struct.pack('<I', h))
        while p != -1:
            va = pe.off2va(p)
            if va: refs.append(va)
            p = pe.data.find(struct.pack('<I', h), p+1)
        print('   refs a', hex(h), '->', [hex(r) for r in refs[:10]])
