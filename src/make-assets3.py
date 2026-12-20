# Premium wallpapers + unified icons for Ishu OS next version
from PIL import Image, ImageDraw, ImageFilter
import math, os, random
BASE=os.path.expanduser("~/workspace/ishu-os-build/overlay/usr/share/ishu")
os.makedirs(BASE+"/icons",exist_ok=True)
random.seed(7)
def wallpaper(name, stops, blobs, light=False):
    W,H=1920,1200
    im=Image.new("RGB",(W,H))
    d=ImageDraw.Draw(im)
    for y in range(H):
        t=y/H
        # multi-stop vertical gradient
        for i in range(len(stops)-1):
            if stops[i][0]<=t<=stops[i+1][0]:
                f=(t-stops[i][0])/(stops[i+1][0]-stops[i][0])
                c=tuple(int(stops[i][1][j]+(stops[i+1][1][j]-stops[i][1][j])*f) for j in range(3))
                break
        d.line([(0,y),(W,y)],fill=c)
    # aurora blobs
    layer=Image.new("RGB",(W,H),(0,0,0)); ld=ImageDraw.Draw(layer)
    for (x,y,r,c) in blobs:
        ld.ellipse([x-r,y-r*0.62,x+r,y+r*0.62],fill=c)
    layer=layer.filter(ImageFilter.GaussianBlur(180))
    from PIL import ImageChops
    im=ImageChops.screen(im,layer) if not light else ImageChops.multiply(im,ImageChops.invert(layer.point(lambda v:v//3)))
    # flowing ribbons
    rib=Image.new("RGBA",(W,H),(0,0,0,0)); rd=ImageDraw.Draw(rib)
    for k,(amp,yy,col,wd) in enumerate([(120,760,(120,200,255,70),90),(90,880,(190,120,255,60),70),(70,640,(80,255,200,45),55)]):
        pts=[(x, yy+amp*math.sin(x/420+k*1.7)+40*math.sin(x/170+k)) for x in range(0,W+40,40)]
        rd.line(pts,fill=col,width=wd,joint="curve")
    rib=rib.filter(ImageFilter.GaussianBlur(38))
    im=Image.alpha_composite(im.convert("RGBA"),rib).convert("RGB")
    # fine grain
    noise=Image.effect_noise((W//2,H//2),10).resize((W,H)).convert("L")
    im=ImageChops.add(im,noise.point(lambda v:(v-128)//14).convert("RGB"))
    im.save(f"{BASE}/{name}.png",optimize=True)
    im.filter(ImageFilter.GaussianBlur(46)).save(f"{BASE}/{name}-blur.png",optimize=True)
    print(name, os.path.getsize(f"{BASE}/{name}.png"))
wallpaper("wallpaper-dark",[(0,(10,12,38)),(0.55,(38,16,84)),(1,(8,20,52))],
 [(420,300,560,(30,60,160)),(1500,240,620,(110,30,160)),(1050,950,700,(20,90,150))])
wallpaper("wallpaper-aurora",[(0,(6,26,44)),(0.5,(10,60,80)),(1,(24,16,70))],
 [(500,260,580,(0,120,110)),(1450,340,640,(40,60,180)),(900,1000,680,(90,30,150))])
wallpaper("wallpaper-sunset",[(0,(44,20,74)),(0.55,(150,52,92)),(1,(240,120,70))],
 [(480,300,560,(120,40,120)),(1480,260,600,(200,80,60)),(1000,980,700,(160,60,90))])
wallpaper("wallpaper-light",[(0,(214,228,252)),(0.55,(232,222,250)),(1,(206,238,248))],
 [(460,300,560,(150,180,240)),(1480,280,600,(210,170,240)),(1000,960,680,(160,220,235))],light=True)
# unified icons: same squircle, gradient, gloss, glyph
def base(c1,c2):
    S=512; im=Image.new("RGBA",(S,S),(0,0,0,0)); d=ImageDraw.Draw(im)
    for y in range(S):
        t=y/(S-1); c=tuple(int(c1[i]+(c2[i]-c1[i])*t) for i in range(3))+(255,)
        d.line([(24,y),(S-24,y)],fill=c)
    mask=Image.new("L",(S,S),0); ImageDraw.Draw(mask).rounded_rectangle([24,24,S-24,S-24],radius=116,fill=255)
    im.putalpha(mask)
    gloss=Image.new("RGBA",(S,S),(0,0,0,0)); gd=ImageDraw.Draw(gloss)
    gd.ellipse([-80,-190,S+80,210],fill=(255,255,255,52)); gloss=gloss.filter(ImageFilter.GaussianBlur(26))
    im=Image.alpha_composite(im,gloss); im.putalpha(mask)
    return im,ImageDraw.Draw(im)
def save(n,im): im.resize((256,256),Image.LANCZOS).save(f"{BASE}/icons/{n}.png"); print(n)
W=(255,255,255,255)
im,d=base((84,184,255),(16,110,235))
d.rounded_rectangle([104,184,408,392],radius=32,fill=W); d.rounded_rectangle([104,144,236,208],radius=24,fill=W)
d.rounded_rectangle([104,232,408,392],radius=32,fill=(196,228,255,255)); save("files",im)
im,d=base((150,150,175),(88,88,112))
for i in range(9):
    x=116+(i%3)*104; y=116+(i//3)*104; d.rounded_rectangle([x,y,x+76,y+76],radius=20,fill=W)
save("apps",im)
im,d=base((52,214,96),(14,140,64))
d.polygon([(132,200),(380,200),(356,408),(156,408)],fill=W); d.arc([184,116,328,260],180,360,fill=W,width=32); save("store",im)
im,d=base((255,218,20),(246,166,32))
d.rounded_rectangle([136,104,376,424],radius=40,fill=W)
for i in range(4): d.rounded_rectangle([180,176+i*56,332,200+i*56],radius=12,fill=(204,204,216,255))
save("notes",im)
im,d=base((62,62,74),(18,18,26))
d.line([(144,168),(232,256),(144,344)],fill=(52,214,96,255),width=40,joint="curve")
d.rounded_rectangle([264,312,376,348],radius=16,fill=W); save("terminal",im)
im,d=base((178,178,190),(108,108,124))
for a in range(0,360,45):
    x=256+124*math.cos(math.radians(a)); y=256+124*math.sin(math.radians(a))
    d.rounded_rectangle([x-26,y-26,x+26,y+26],radius=16,fill=W)
d.ellipse([176,176,336,336],fill=W); d.ellipse([224,224,288,288],fill=(108,108,124,255)); save("settings",im)
im,d=base((236,236,242),(182,182,196))
d.polygon([(160,192),(352,192),(332,424),(180,424)],fill=(140,140,160,255))
d.rounded_rectangle([128,152,384,188],radius=16,fill=(108,108,124,255))
d.rounded_rectangle([216,112,296,152],radius=16,fill=(108,108,124,255)); save("trash",im)
im,d=base((255,120,90),(235,60,80))
d.rounded_rectangle([120,300,176,400],radius=14,fill=W); d.rounded_rectangle([228,220,284,400],radius=14,fill=W)
d.rounded_rectangle([336,140,392,400],radius=14,fill=W); save("tasks",im)
im,d=base((90,200,250),(30,120,230))
d.rounded_rectangle([140,104,372,424],radius=36,fill=W)
for r in range(3):
    for c in range(3):
        d.ellipse([176+c*64,190+r*64,220+c*64,234+r*64],fill=(120,180,240,255))
save("calc",im)
im,d=base((40,40,54),(16,16,24))
d.ellipse([104,104,408,408],fill=W); d.line([(256,256),(256,160)],fill=(30,30,40,255),width=26)
d.line([(256,256),(330,300)],fill=(255,90,80,255),width=22); save("clock",im)
im,d=base((170,110,250),(110,60,220))
d.rounded_rectangle([104,140,408,372],radius=32,fill=W)
d.polygon([(140,340),(230,230),(300,300),(350,250),(380,340)],fill=(150,200,255,255))
d.ellipse([316,176,364,224],fill=(255,210,60,255)); save("viewer",im)
