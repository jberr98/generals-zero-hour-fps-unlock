import re
pat = "A1 ? ? ? ? 8B 50 04 8D 48 04 FF 52 10 8B 0D ? ? ? ? 8B 01 FF 50 10 8B 0D ? ? ? ? 8B 11 FF 52 10 8B 0D ? ? ? ? E8 ? ? ? ? 8B 0D ? ? ? ? 85 C9 74 05"
tokens = pat.split()
rx = b''.join(b'.' if t == '?' else re.escape(bytes([int(t,16)])) for t in tokens)
data = open(r'reference\Game.dat','rb').read()
hits = [m.start() for m in re.finditer(rx, data, re.DOTALL)]
print('longitud firma:', len(tokens), 'bytes; coincidencias:', len(hits))
for h in hits:
    print(hex(h), '-> VA', hex(0x400000 + h - 0x1000))
