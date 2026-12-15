import struct
from pe import PE
pe = PE(r'reference\Game.dat')
text = next(s for s in pe.sections if s['name']=='.text')
code = pe.data[text['ptr']:text['ptr']+text['rsz']]
base = pe.image_base + text['va']
# find functions with two calls to 0x8f8350 (timeGetTime) less than 40 bytes apart
target = 0x8f8350
calls=[]
for i in range(len(code)-5):
    if code[i]==0xE8:
        rel = struct.unpack_from('<i', code, i+1)[0]
        if base+i+5+rel == target:
            calls.append(base+i)
print('calls to timeGetTime:', len(calls))
for a,b in zip(calls, calls[1:]):
    if 0 < b-a < 40:
        print('par cercano en', hex(a-16), 'dist', b-a)
