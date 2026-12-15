import re
from pe import PE
pe = PE(r'reference\Game.dat')
pat = "56 8B F1 8A 8E 34 01 00 00 32 C0 84 C9 74 09 8B CE E8 ? ? ? ? B0 01 8A 8E 10 01 00 00 84 C9 74 09"
tokens = pat.split()
rx = b''.join(b'.' if t=='?' else re.escape(bytes([int(t,16)])) for t in tokens)
hits = [m.start() for m in re.finditer(rx, pe.data, re.DOTALL)]
print('updateCameraMovements sig hits:', [(hex(h), hex(pe.off2va(h) or 0)) for h in hits])
