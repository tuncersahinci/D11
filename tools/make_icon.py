"""Draws the icon: res/icon.ico for Windows, res/icon.icns for Mac, and the one for iOS, which has no frame: the system cuts its corners. python tools/make_icon.py"""
import os
from PIL import Image,ImageDraw
R=os.path.dirname(os.path.abspath(__file__))+'/../res/'; im=Image.new('RGBA',(32,32)); d=ImageDraw.Draw(im)
d.rectangle([1,3,30,28],fill='#e8e6dc'); d.rectangle([3,1,28,30],fill='#e8e6dc'); d.rectangle([3,3,28,28],fill='#181a1e')
for a,b in (((5,17),(8,18)),((8,8),(9,18)),((8,8),(14,9)),((14,8),(15,18)),((14,17),(20,18)),((20,8),(21,18)),((20,8),(26,9)),((26,8),(27,18))): d.rectangle([*a,*b],fill='#7be08a')      # a square wave
for i in range(6): d.rectangle([5+i*4,21,7+i*4,26],fill='#ffc24a' if i==2 else '#e8e6dc')      # over a row of keys
im.resize((256,256),0).save(R+'icon.ico',sizes=[(s,s) for s in (16,32,48,64,128,256)]); im.resize((1024,1024),0).save(R+'icon.icns'); im.resize((256,256),0).save(R+'icon.png')
ios=Image.new('RGB',(32,32),'#181a1e'); ios.paste(im.crop((4,4,28,28)).convert('RGB'),(4,3)); ios.resize((1024,1024),0).save(R+'../ios/App/Assets.xcassets/AppIcon.appiconset/icon.png')
