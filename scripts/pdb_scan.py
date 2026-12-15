import re, struct
data=open(r'reference\Game.dat','rb').read()
for m in re.finditer(rb'[\x20-\x7e]*\.pdb[\x20-\x7e]*', data):
    print(m.group(0).decode('latin1'))
# PE debug directory
pe=struct.unpack_from('<I',data,0x3C)[0]
opt=pe+24
magic=struct.unpack_from('<H',data,opt)[0]
dd=opt+(96 if magic==0x10B else 112)
dbg_rva,dbg_size=struct.unpack_from('<II',data,dd+6*8)
print('debug dir rva/size',hex(dbg_rva),hex(dbg_size))
# map rva->file offset via sections
nsec=struct.unpack_from('<H',data,pe+6)[0]
opt_size=struct.unpack_from('<H',data,pe+20)[0]
sec=pe+24+opt_size
def rva2off(rva):
    for i in range(nsec):
        o=sec+i*40
        vsz,va,rsz,ptr=struct.unpack_from('<IIII',data,o+8)
        if va<=rva<va+max(vsz,rsz): return ptr+(rva-va)
for i in range(dbg_size//28):
    o=rva2off(dbg_rva)+i*28
    chars,ts,maj,minr,dtype,dsize,daddr,dptr=struct.unpack_from('<IIHHIIII',data,o)
    print('debug entry type',dtype,'size',dsize,'addr',hex(daddr),'ptr',hex(dptr))
    if dptr and dsize: print(repr(data[dptr:dptr+dsize]))
