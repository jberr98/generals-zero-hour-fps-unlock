import re
data=open(r'reference\Game.dat','rb').read()
names=set()
for m in re.finditer(rb'\.\?A[VU][^\x00]{2,80}', data):
    s=m.group(0).decode('latin1')
    if re.search(r'GameEngine|GameLogic|GameClient|W3DDisplay|W3DModelDraw|Display|Drawable|RenderObj|Animatable|Win32', s):
        names.add(s)
for s in sorted(names): print(s)
print('total .?AV/.?AU strings:', len(set(m.group(0) for m in re.finditer(rb'\.\?A[VU][^\x00]{2,80}', data))))
