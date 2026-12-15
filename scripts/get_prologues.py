from pe import PE
pe = PE(r'reference\Game.dat')
for va in (0x73dde0, 0x4a3800, 0x7aabd0):
    off = pe.va2off(va)
    print(hex(va), pe.data[off:off+32].hex())
