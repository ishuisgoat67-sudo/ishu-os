from PIL import Image, ImageDraw
import os
OUT="overlay/usr/share/ishu/icons"
os.makedirs(OUT,exist_ok=True)
def base(c1,c2):
    im=Image.new("RGBA",(256,256),(0,0,0,0))
    d=ImageDraw.Draw(im)
    for y in range(256):
        t=y/255
        c=tuple(int(c1[i]+(c2[i]-c1[i])*t) for i in range(3))+(255,)
        d.line([(12,y),(244,y)],fill=c)
    mask=Image.new("L",(256,256),0)
    ImageDraw.Draw(mask).rounded_rectangle([12,12,244,244],radius=58,fill=255)
    im.putalpha(mask)
    return im,ImageDraw.Draw(im)
def save(name,im): im.save(os.path.join(OUT,name+".png")); print(name)
W=(255,255,255,255)
im,d=base((77,178,255),(20,119,230))
d.rounded_rectangle([52,92,204,196],radius=16,fill=W)
d.rounded_rectangle([52,72,118,104],radius=12,fill=W)
d.rounded_rectangle([52,116,204,196],radius=16,fill=(191,224,255,255)); save("files",im)
im,d=base((142,142,163),(85,85,107))
for i in range(9):
    x=58+(i%3)*52; y=58+(i//3)*52
    d.rounded_rectangle([x,y,x+38,y+38],radius=10,fill=W)
save("apps",im)
im,d=base((48,209,88),(18,138,62))
d.polygon([(66,100),(190,100),(178,204),(78,204)],fill=W)
d.arc([92,58,164,130],180,360,fill=W,width=16); save("store",im)
im,d=base((255,214,10),(245,166,35))
d.rounded_rectangle([68,52,188,212],radius=20,fill=W)
for i in range(4): d.rounded_rectangle([90,88+i*28,166,100+i*28],radius=6,fill=(201,201,212,255))
save("notes",im)
im,d=base((58,58,68),(20,20,26))
d.line([(72,84),(116,128),(72,172)],fill=(48,209,88,255),width=20,joint="curve")
d.rounded_rectangle([132,156,188,174],radius=8,fill=W); save("terminal",im)
im,d=base((174,174,184),(110,110,124))
import math
for a in range(0,360,45):
    x=128+62*math.cos(math.radians(a)); y=128+62*math.sin(math.radians(a))
    d.rounded_rectangle([x-13,y-13,x+13,y+13],radius=8,fill=W)
d.ellipse([88,88,168,168],fill=W); d.ellipse([112,112,144,144],fill=(110,110,124,255)); save("settings",im)
im,d=base((232,232,238),(185,185,198))
d.polygon([(80,96),(176,96),(166,212),(90,212)],fill=(142,142,163,255))
d.rounded_rectangle([64,76,192,94],radius=8,fill=(110,110,124,255))
d.rounded_rectangle([108,56,148,76],radius=8,fill=(110,110,124,255)); save("trash",im)
# logo white + dark
for name,col in [("logo",W),("logo-dark",(28,28,34,255))]:
    im=Image.new("RGBA",(256,256),(0,0,0,0)); d=ImageDraw.Draw(im)
    d.ellipse([98,22,158,82],fill=col)
    d.rounded_rectangle([76,104,180,236],radius=52,fill=col)
    d.rounded_rectangle([112,140,144,236],radius=16,fill=(0,0,0,0))
    # cut inner arch via alpha
    px=im.load()
    for y in range(140,237):
        for x in range(112,145):
            if (x-128)**2+(y-156)**2<256 or y>=156: px[x,y]=(0,0,0,0)
    save(name,im)
