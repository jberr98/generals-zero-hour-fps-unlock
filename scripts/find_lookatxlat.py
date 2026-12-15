import struct
from pe import PE
pe = PE(r'reference\Game.dat')
const_pat = struct.pack('<I', 0x946654)
gd_pat = bytes.fromhex('bc81a300')
refs=[]
q = pe.data.find(const_pat)
while q != -1:
    a = pe.off2va(q)
    if a: refs.append(a)
    q = pe.data.find(const_pat, q+1)
print('refs a 100.0f:', len(refs))
for a in refs:
    off = pe.va2off(a)
    win = pe.data[max(0,off-160):off+160]
    if gd_pat in win:
        print('  candidato en', hex(a))
