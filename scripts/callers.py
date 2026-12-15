import struct
from pe import PE
pe = PE(r'reference\Game.dat')
text = next(s for s in pe.sections if s['name']=='.text')
code = pe.data[text['ptr']:text['ptr']+text['rsz']]
base = pe.image_base + text['va']
target = 0x83d000
callers = []
for i in range(len(code)-5):
    if code[i] == 0xE8:
        rel = struct.unpack_from('<i', code, i+1)[0]
        if base + i + 5 + rel == target:
            callers.append(base + i)
print('callers de 0x%x: %s' % (target, [hex(c) for c in callers]))
