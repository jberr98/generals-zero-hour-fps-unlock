import struct
from pe import PE
pe = PE(r'reference\Game.dat')
text = next(s for s in pe.sections if s['name']=='.text')
code = pe.data[text['ptr']:text['ptr']+text['rsz']]
base = pe.image_base + text['va']
# instructions 'mov dword ptr [reg+disp8/32], 0x21' (33)
pat = bytes.fromhex('21 00 00 00')
target_call = 0x8f8350
hits=[]
# localizar los call a timeGetTime
calls=[]
for i in range(len(code)-5):
    if code[i]==0xE8:
        rel = struct.unpack_from('<i', code, i+1)[0]
        if base+i+5+rel == target_call:
            calls.append(i)
calls.sort()
import bisect
# for each '21 00 00 00' check for a c7 opcode before it and a timeGetTime call within 120 bytes
for i in range(len(code)-4):
    if code[i:i+4] == pat and i>=10 and code[i-10] in (0xc7,):
        pass
# simpler: search for c7 44 24 xx 21 00 00 00 and c7 45 xx 21 00 00 00
import re
for rx in (rb'\xc7\x44\x24.\x21\x00\x00\x00', rb'\xc7\x45.\x21\x00\x00\x00', rb'\xc7\x40.\x21\x00\x00\x00', rb'\xc7\x41.\x21\x00\x00\x00'):
    for m in re.finditer(rx, code, re.DOTALL):
        idx = m.start()
        # llamada a timeGetTime en +-120 bytes?
        j = bisect.bisect_left(calls, idx)
        near = [c for c in calls[max(0,j-3):j+3] if abs(c-idx) < 150]
        if near:
            print('cand', hex(base+idx), 'timeGetTime calls', [hex(base+c) for c in near])
