import struct
from pe import PE
pe = PE(r'reference\Game.dat')
text = next(s for s in pe.sections if s['name']=='.text')
code = pe.data[text['ptr']:text['ptr']+text['rsz']]
base = pe.image_base + text['va']
target = 0xa71d9c
# find any direct write to the SyncTime global (mov [abs], reg with imm)
patterns = [b'\xa3'+struct.pack('<I',target), b'\x89\x0d'+struct.pack('<I',target), b'\x89\x15'+struct.pack('<I',target), b'\x89\x1d'+struct.pack('<I',target), b'\x89\x35'+struct.pack('<I',target)]
hits=[]
for pat in patterns:
    p=code.find(pat)
    while p!=-1:
        hits.append(base+p); p=code.find(pat,p+1)
print('escritores de SyncTime:', [hex(h) for h in sorted(set(hits))])
for h in sorted(set(hits)):
    off = h - base
    print(hex(h), code[off-12:off+8].hex())
