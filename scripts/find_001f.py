import struct
from pe import PE
pe = PE(r'reference\Game.dat')
for name,val in (('0.01f',0x3c23d70a),):
    pat=struct.pack('<I',val)
    off=pe.data.find(pat)
    vals=[]
    while off!=-1:
        va=pe.off2va(off)
        if va: vals.append(va)
        off=pe.data.find(pat,off+1)
    print(name, [hex(v) for v in vals[:10]])
    for v in vals[:10]:
        refs=[]; p=pe.data.find(struct.pack('<I',v))
        while p!=-1:
            a=pe.off2va(p)
            if a: refs.append(a)
            p=pe.data.find(struct.pack('<I',v),p+1)
        print('  ', hex(v), '->', [hex(r) for r in refs[:12]])
