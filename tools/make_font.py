"""Turns the pixel font into src/font.bin: 95 letters, 16 rows of 16 bits each, then the width. python tools/make_font.py <PixelOperator-Bold.ttf>"""
import os,sys,struct
from PIL import Image,ImageDraw,ImageFont
F=ImageFont.truetype(sys.argv[1],16); out=b''
for c in range(32,127):
    g=Image.new('1',(16,16)); d=ImageDraw.Draw(g); d.fontmode='1'; d.text((0,0),chr(c),font=F,fill=1); out+=b''.join(struct.pack('<H',sum(1<<x for x in range(16) if g.getpixel((x,y)))) for y in range(16))+struct.pack('<H',round(d.textlength(chr(c),font=F)))
open(os.path.dirname(os.path.abspath(__file__))+'/../src/font.bin','wb').write(out); print(len(out),'bytes')
