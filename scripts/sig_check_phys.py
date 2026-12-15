import re
from pe import PE
pe = PE(r'reference\Game.dat')
pat = "83 EC 10 56 8B F1 8B 86 88 00 00 00 85 C0 0F 84 ? ? ? ? F6 80 10 01 00 00 08 0F 85 ? ? ? ? A1 ? ? ? ? 8A 88 14 07 00 00 84 C9"
tokens = pat.split()
rx = b''.join(b'.' if t=='?' else re.escape(bytes([int(t,16)])) for t in tokens)
hits = [m.start() for m in re.finditer(rx, pe.data, re.DOTALL)]
print('applyPhysicsXform sig hits:', len(hits), [hex(pe.off2va(h) or 0) for h in hits])
