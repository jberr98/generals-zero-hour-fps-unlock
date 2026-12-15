import re
from pe import PE
pe = PE(r'reference\Game.dat')
def check(name, pat):
    tokens = pat.split()
    rx = b''.join(b'.' if t=='?' else re.escape(bytes([int(t,16)])) for t in tokens)
    hits = [m.start() for m in re.finditer(rx, pe.data, re.DOTALL)]
    print(name, 'hits:', len(hits), [hex(pe.off2va(h) or 0) for h in hits])

check('transitions', "83 EC 08 53 55 8B E9 8B 45 14 56 8B 75 0C 33 DB 3B C6 74 05 89 45 18 EB 03 89 5D 18 3B F3")
check('calcPhysics', "53 55 8B E9 8B 85 88 00 00 00 85 C0 56 57 74 08 8B 80 7C 01 00 00 EB 02 33 C0")
