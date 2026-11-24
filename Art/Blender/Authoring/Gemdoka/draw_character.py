import json,sys
from PIL import Image,ImageDraw
from pathlib import Path
p=Path(sys.argv[1]);data=json.loads(p.read_text());image=Image.new('RGB',(1600,900),(32,32,46));draw=ImageDraw.Draw(image)
for cell,a in enumerate(data):
    x=(cell%8)*200+100;y=(cell//8)*300+260
    draw.text((x-80,y-250),a['clip']+' '+str(a['direction']),fill='white')
    vs=a['vertices']
    for i in range(0,len(vs),3):
        tri=vs[i:i+3];c=tuple(max(0,min(255,round(v*255))) for v in tri[0][2:5])
        draw.polygon([(x+t[0]*2.5,y+t[1]*2.5) for t in tri],fill=c)
image.save(p.with_suffix('.png'));print(p.with_suffix('.png'))
