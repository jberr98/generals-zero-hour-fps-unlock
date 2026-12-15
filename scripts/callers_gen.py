import struct, sys
from pe import PE
pe = PE(r'reference\Game.dat')
text = next(s for s in pe.sections if s['name']=='.text')
code = pe.data[text['ptr']:text['ptr']+text['rsz']]
base = pe.image_base + text['va']
target = int(sys.argv[1], 16) if len(sys.argv)>1 else 0x476A90
callers=[]; refs=[]
for i in range(len(code)-5):
    if code[i]==0xE8:
        rel = struct.unpack_from('<i', code, i+1)[0]
        if base+i+5+rel == target: callers.append(base+i)
pat = struct.pack('<I', target)
p = code.find(pat)
while p!=-1:
    refs.append(base+p); p = code.find(pat, p+1)
print('callers de %x:' % target, [hex(c) for c in callers])
print('references (possible vtable):', [hex(r) for r in refs[:30]])
