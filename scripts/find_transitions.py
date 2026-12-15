import struct
from pe import PE
pe = PE(r'reference\Game.dat')
for needle in (b'Data\\INI\\WindowTransitions.ini\x00', b'WindowTransitions.ini'):
    off = pe.data.find(needle)
    if off != -1:
        va = pe.off2va(off)
        print(needle, 'at', hex(va or 0))
        if va:
            q = pe.data.find(struct.pack('<I', va))
            while q != -1:
                print('  ref', hex(pe.off2va(q) or 0))
                q = pe.data.find(struct.pack('<I', va), q+1)
        break
