import re
data = open(r'reference\Game.dat','rb').read()
for m in re.finditer(rb'[\x20-\x7e]{5,}', data):
    s = m.group(0).decode('latin1')
    if re.search(r'(?i)water|wave|shore|tracks\.dat|\.wtr', s):
        print(hex(m.start()), repr(s[:90]))
