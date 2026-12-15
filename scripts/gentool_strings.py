import re
data = open(r'C:\Programas\Steam\steamapps\common\Command & Conquer Generals - Zero Hour\d3d8.dll','rb').read()
pats = re.compile(rb'(?i)(fps|options\.ini|gentool|d3d8\.cfg|\.ini|registry|software\\|replays?\\|skirmish\.ini)')
seen=set()
for m in re.finditer(rb'[\x20-\x7e]{4,80}', data):
    s=m.group(0)
    if pats.search(s):
        t=s.decode('latin1')
        if t not in seen and len(seen) < 70:
            seen.add(t); print(repr(t))
