import re
from pe import PE
pe = PE(r'reference\Game.dat')
def check(name, pat):
    tokens = pat.split()
    rx = b''.join(b'.' if t=='?' else re.escape(bytes([int(t,16)])) for t in tokens)
    hits = [m.start() for m in re.finditer(rx, pe.data, re.DOTALL)]
    print(name, 'hits:', len(hits), [hex(pe.off2va(h) or 0) for h in hits[:8]])

check('Display::draw', "64 A1 00 00 00 00 6A FF 68 ? ? ? ? 50 A1 ? ? ? ? 64 89 25 00 00 00 00 83 EC 34 85 C0 53 55 56 57 8B E9")
check('GameLogic::update', "6A FF 68 ? ? ? ? 64 A1 00 00 00 00 50 64 89 25 00 00 00 00 83 EC 1C 53 55 56 57 8B F9 8A 5F 54")
check('TerrainVisual::update', "56 8B F1 E8 ? ? ? ? 8B 4E 10 85 C9 5E 74 05 E9 ? ? ? ? C3")
