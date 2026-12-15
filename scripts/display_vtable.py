import struct
from pe import PE
pe = PE(r'reference\Game.dat')
rdata = next(s for s in pe.sections if s['name']=='.rdata')
blob = pe.data[rdata['ptr']:rdata['ptr']+rdata['rsz']]
base = pe.image_base + rdata['va']
target = 0x73dde0
hits=[]
q = blob.find(struct.pack('<I', target))
while q != -1:
    if q % 4 == 0: hits.append(q)
    q = blob.find(struct.pack('<I', target), q+1)
for h in hits:
    slot = h//4
    print('vtable con draw en slot', slot, 'base', hex(base + (slot-5)*4))
    for i in range(slot-5, slot+16):
        v = struct.unpack_from('<I', blob, i*4)[0]
        print('  [%2d] +0x%02x 0x%08x' % (i-(slot-5), (i-(slot-5))*4, v))
