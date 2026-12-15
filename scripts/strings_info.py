import re
pats = re.compile(rb'(?i)(game\.dat|steam|version\s*1\.0|shockwave|zero hour|generals|sage|thyme|build)')
for path in (r'reference\Generals.exe', r'reference\Game.dat'):
    data = open(path, 'rb').read()
    print('=====', path, '=====')
    seen = set()
    for m in re.finditer(rb'[\x20-\x7e]{5,}', data):
        s = m.group(0).decode('latin1')
        if pats.search(m.group(0)) and s not in seen:
            seen.add(s)
            print(repr(s))
            if len(seen) >= 45:
                break
