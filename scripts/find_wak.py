import struct
from pe import PE
pe = PE(r'reference\Game.dat')
s = pe.data.find(b'.wak\x00')
print('string .wak at file', hex(s), 'va', hex(pe.off2va(s) or 0))
for pat_str in ('.wak',):
    p = s
    for i in range(1):
        off = s
# find references to the string (in .text as push imm, or in .rdata)
va = pe.off2va(s)
if va:
    q = pe.data.find(struct.pack('<I', va))
    while q != -1:
        print('ref', hex(pe.off2va(q) or 0), 'off', hex(q))
        q = pe.data.find(struct.pack('<I', va), q+1)
