import struct
from pe import PE
pe = PE(r'reference\Game.dat')
off = pe.va2off(0x945240)
for i in range(10):
    name_ptr, fn, user, field_off = struct.unpack_from('<IIII', pe.data, off + i*16)
    if name_ptr:
        no = pe.va2off(name_ptr)
        name = pe.data[no:no+48].split(b'\x00')[0].decode('latin1', 'replace') if no else '?'
        print('%-32s off=0x%03x fn=0x%08x' % (name, field_off, fn))
