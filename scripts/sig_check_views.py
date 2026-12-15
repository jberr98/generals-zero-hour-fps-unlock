import re
from pe import PE
pe = PE(r'reference\Game.dat')
pat = "56 8B 71 18 85 F6 74 1A 8B 06 8B CE FF 90 4C 01 00 00 8B 16 8B CE FF 92 84 01 00 00 8B F0 85 F6 75 E6 5E C3"
tokens = pat.split()
rx = b''.join(re.escape(bytes([int(t,16)])) for t in tokens)
hits = [m.start() for m in re.finditer(rx, pe.data, re.DOTALL)]
print('updateViews sig hits:', [(hex(h), hex(pe.off2va(h) or 0)) for h in hits])
