"""Minimal PE32 helpers: sections, VA -> offset and reading."""
import struct


class PE:
    def __init__(self, path):
        self.data = open(path, 'rb').read()
        d = self.data
        self.image_base = None
        pe = struct.unpack_from('<I', d, 0x3C)[0]
        machine, nsec = struct.unpack_from('<HH', d, pe + 4)
        opt = pe + 24
        magic = struct.unpack_from('<H', d, opt)[0]
        if magic != 0x10B:
            raise ValueError('no es PE32')
        self.image_base = struct.unpack_from('<I', d, opt + 28)[0]
        opt_size = struct.unpack_from('<H', d, pe + 20)[0]
        sec = opt + opt_size
        self.sections = []
        for i in range(nsec):
            o = sec + i * 40
            name = d[o:o + 8].rstrip(b'\x00').decode('latin1')
            vsz, va, rsz, ptr = struct.unpack_from('<IIII', d, o + 8)
            self.sections.append(dict(name=name, va=va, vsz=vsz, rsz=rsz, ptr=ptr))

    def va2off(self, va):
        rva = va - self.image_base
        for s in self.sections:
            if s['va'] <= rva < s['va'] + max(s['vsz'], s['rsz']):
                return s['ptr'] + (rva - s['va'])
        return None

    def read(self, va, n):
        off = self.va2off(va)
        if off is None:
            return None
        return self.data[off:off + n]

    def off2va(self, off):
        for s in self.sections:
            if s['ptr'] <= off < s['ptr'] + s['rsz']:
                return self.image_base + s['va'] + (off - s['ptr'])
        return None
