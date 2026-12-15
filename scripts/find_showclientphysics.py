import struct, re
from pe import PE
pe = PE(r'reference\Game.dat')
s = pe.data.find(b'ShowClientPhysics\x00')
print('string at', hex(pe.off2va(s) or 0))
va = pe.off2va(s)
q = pe.data.find(struct.pack('<I', va))
while q != -1:
    a = pe.off2va(q)
    if a:
        # table entry: name, fn, user, offset
        off = struct.unpack_from('<I', pe.data, q+12)[0]
        print('table entry at', hex(a), 'field offset = 0x%x' % off)
    q = pe.data.find(struct.pack('<I', va), q+1)
