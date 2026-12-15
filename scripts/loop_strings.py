import re
data = open(r'reference\Game.dat','rb').read()
pat = re.compile(rb'(?i)(frame|fps|tick|logic|anim|pdb|time.?step|render)')
seen=[]
for m in re.finditer(rb'[\x20-\x7e]{6,}', data):
    s=m.group(0).decode('latin1')
    if pat.search(m.group(0)):
        seen.append(s)
    if len(seen)>=140: break
for s in seen: print(repr(s))
