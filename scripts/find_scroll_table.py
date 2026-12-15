import struct
from pe import PE
pe = PE(r'reference\Game.dat')
s = pe.data.find(b'HorizontalScrollSpeedFactor\x00')
print('string file off', hex(s), 'va', hex(pe.off2va(s)))
va = pe.off2va(s)
refs=[]
q = pe.data.find(struct.pack('<I', va))
while q != -1:
    a = pe.off2va(q)
    if a: refs.append((a, q))
    q = pe.data.find(struct.pack('<I', va), q+1)
for a, off in refs:
    print('ref at', hex(a), 'file off', hex(off))
    # dump 4 dwords before/after (table entry)
    for k in range(-4, 5):
        v = struct.unpack_from('<I', pe.data, off + k*4)[0]
        print('   %+d: 0x%08x' % (k, v))
