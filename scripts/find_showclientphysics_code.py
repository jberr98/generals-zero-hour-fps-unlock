import re
from pe import PE
pe = PE(r'reference\Game.dat')
text = next(s for s in pe.sections if s['name']=='.text')
code = pe.data[text['ptr']:text['ptr']+text['rsz']]
base = pe.image_base + text['va']
# mov eax/ecx/edx, [0xa381bc]
for m in re.finditer(rb'[\xa1\x8b\x0d\x8b\x15]\xbc\x81\xa3\x00', code):
    i = m.start()
    win = code[i:i+40]
    if b'\x14\x07\x00\x00' in win:
        print(hex(base+i), win[:36].hex())
