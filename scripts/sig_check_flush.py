import re
from pe import PE
pe = PE(r'reference\Game.dat')
pat = "55 8B EC 81 EC 8C 00 00 00 A1 ? ? ? ? 53 56 57 8B F9 8A 48 74 84 C9 0F 84"
tokens = pat.split()
rx = b''.join(b'.' if t=='?' else re.escape(bytes([int(t,16)])) for t in tokens)
hits = [m.start() for m in re.finditer(rx, pe.data, re.DOTALL)]
print('flush sig hits:', [(hex(h), hex(pe.off2va(h) or 0)) for h in hits])
