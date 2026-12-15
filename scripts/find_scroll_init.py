from pe import PE
pe = PE(r'reference\Game.dat')
text = next(s for s in pe.sections if s['name']=='.text')
code = pe.data[text['ptr']:text['ptr']+text['rsz']]
base = pe.image_base + text['va']
imm = bytes.fromhex('0000803f')
hits=[]
p = code.find(imm)
while p != -1:
    # instruction c7 8x/4x before imm (modrm then disp32 then imm)
    if p >= 10 and code[p-10] == 0xc7 and (code[p-9] & 0x38) in (0x00, 0x08):
        hits.append(base + p - 10)
    p = code.find(imm, p+1)
# pares cercanos (< 40 bytes)
for i, a in enumerate(hits):
    for b in hits[i+1:i+4]:
        if b - a < 40:
            print('par en', hex(a), hex(b), 'dist', b-a)
