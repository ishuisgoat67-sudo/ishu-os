#!/usr/bin/env python3
"""Generate original Ishu OS artwork: wallpapers, boot image, SVG icons."""
import os, math
from PIL import Image, ImageDraw, ImageFilter

ROOT = os.path.join(os.path.dirname(__file__), "..", "overlay", "usr", "share", "ishu")
ICONS = os.path.join(ROOT, "icons")
os.makedirs(ICONS, exist_ok=True)

def lerp(a, b, t): return tuple(int(a[i] + (b[i]-a[i])*t) for i in range(3))

def wallpaper(path, top, mid, bot, glow, glow2, dark=True):
    W, H = 1920, 1080
    small = Image.new("RGB", (480, 270))
    px = small.load()
    for y in range(270):
        t = y/269
        c = lerp(top, mid, t*2) if t < .5 else lerp(mid, bot, (t-.5)*2)
        for x in range(480):
            # diagonal light sweep + two soft glows
            d1 = math.hypot(x-360, y-60)/300
            d2 = math.hypot(x-90, y-230)/280
            sweep = max(0, 1-abs((x/480 + y/270)-1.05)*2.2)*0.10
            r = c[0] + glow[0]*max(0,1-d1)**2 + glow2[0]*max(0,1-d2)**2 + sweep*90
            g = c[1] + glow[1]*max(0,1-d1)**2 + glow2[1]*max(0,1-d2)**2 + sweep*90
            b = c[2] + glow[2]*max(0,1-d1)**2 + glow2[2]*max(0,1-d2)**2 + sweep*110
            px[x, y] = (min(255,int(r)), min(255,int(g)), min(255,int(b)))
    img = small.resize((W, H), Image.BICUBIC)
    d = ImageDraw.Draw(img, "RGBA")
    # original geometric arch motif, bottom right, very subtle
    for i, r in enumerate(range(560, 120, -72)):
        a = 26 if dark else 20
        d.arc([W-180-r, H+180-r, W-180+r, H+180+r], 90, 270, fill=(255,255,255,a), width=3)
    img.save(path, optimize=True)
    print(path, os.path.getsize(path))

wallpaper(os.path.join(ROOT,"wallpaper-dark.png"),
          (16,18,44),(38,28,86),(10,34,58),(70,40,110),(0,70,90),True)
wallpaper(os.path.join(ROOT,"wallpaper-light.png"),
          (214,226,250),(238,232,252),(205,236,238),(40,30,60),(0,40,40),False)
# blurred lock variant from dark
im = Image.open(os.path.join(ROOT,"wallpaper-dark.png")).resize((960,540))
im = im.filter(ImageFilter.GaussianBlur(28)).resize((1920,1080))
im.save(os.path.join(ROOT,"wallpaper-blur.png"), optimize=True)
print("blur", os.path.getsize(os.path.join(ROOT,"wallpaper-blur.png")))

# Boot image: pitch black, white geometric logo, thin rounded loading bar
boot = Image.new("RGB",(1920,1080),(0,0,0))
d = ImageDraw.Draw(boot)
cx, cy, s = 960, 470, 120
# geometric "i": dot + arch stem (original mark)
d.ellipse([cx-26, cy-s, cx+26, cy-s+52], fill=(255,255,255))
d.rounded_rectangle([cx-52, cy-s+78, cx+52, cy+s], radius=52, fill=(255,255,255))
d.rounded_rectangle([cx-20, cy-s+118, cx+20, cy+s], radius=20, fill=(0,0,0))
# loading bar track + fill
d.rounded_rectangle([cx-150, cy+s+70, cx+150, cy+s+78], radius=4, fill=(60,60,60))
d.rounded_rectangle([cx-150, cy+s+70, cx+30, cy+s+78], radius=4, fill=(255,255,255))
boot.save(os.path.join(ROOT,"boot.png"), optimize=True)
print("boot", os.path.getsize(os.path.join(ROOT,"boot.png")))

# SVG icons: rounded squircle + simple original glyphs
def icon(name, c1, c2, glyph):
    svg = f'''<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 128 128">
<defs><linearGradient id="g" x1="0" y1="0" x2="0" y2="1">
<stop offset="0" stop-color="{c1}"/><stop offset="1" stop-color="{c2}"/></linearGradient></defs>
<rect x="6" y="6" width="116" height="116" rx="30" fill="url(#g)"/>
{glyph}</svg>'''
    open(os.path.join(ICONS,name+".svg"),"w").write(svg)

W='fill="#ffffff"'
icon("files","#4db2ff","#1477e6",
 f'<path d="M28 44 a8 8 0 0 1 8-8 h22 l10 12 h24 a8 8 0 0 1 8 8 v32 a8 8 0 0 1-8 8 H36 a8 8 0 0 1-8-8 z" {W} opacity=".95"/>'
 f'<path d="M28 58 h72 v30 a8 8 0 0 1-8 8 H36 a8 8 0 0 1-8-8 z" fill="#bfe0ff"/>')
icon("apps","#8e8ea3","#55556b",
 ''.join(f'<rect x="{30+ (i%3)*26}" y="{30+(i//3)*26}" width="18" height="18" rx="5" {W}/>' for i in range(9)))
icon("store","#30d158","#128a3e",
 f'<path d="M34 48 h60 l-6 52 a8 8 0 0 1-8 7 H48 a8 8 0 0 1-8-7 z" {W}/>'
 f'<path d="M48 48 a16 16 0 0 1 32 0" fill="none" stroke="#ffffff" stroke-width="8"/>')
icon("notes","#ffd60a","#f5a623",
 f'<rect x="34" y="26" width="60" height="76" rx="10" {W}/>'
 ''.join(f'<rect x="45" y="{44+i*14}" width="38" height="6" rx="3" fill="#c9c9d4"/>' for i in range(4)))
icon("terminal","#3a3a44","#14141a",
 f'<path d="M36 42 l22 22-22 22" fill="none" stroke="#30d158" stroke-width="10" stroke-linecap="round" stroke-linejoin="round"/>'
 f'<rect x="66" y="78" width="28" height="9" rx="4" {W}/>')
icon("settings","#aeaeb8","#6e6e7c",
 f'<circle cx="64" cy="64" r="17" {W}/>'
 + ''.join(f'<rect x="58" y="22" width="12" height="22" rx="6" {W} transform="rotate({a} 64 64)"/>' for a in range(0,360,45))
 + '<circle cx="64" cy="64" r="8" fill="#6e6e7c"/>')
icon("trash","#e8e8ee","#b9b9c6",
 f'<path d="M40 46 h48 l-5 56 a8 8 0 0 1-8 7 H53 a8 8 0 0 1-8-7 z" fill="#8e8ea3"/>'
 f'<rect x="32" y="36" width="64" height="9" rx="4" fill="#6e6e7c"/><rect x="54" y="26" width="20" height="9" rx="4" fill="#6e6e7c"/>')
# logo (white on transparent, for bar/about) + dark variant
logo = '''<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 128 128">
<circle cx="64" cy="26" r="15" fill="{c}"/>
<path d="M38 58 a26 26 0 0 1 52 0 v52 a6 6 0 0 1-6 6 H72 V64 a8 8 0 0 0-16 0 v52 H44 a6 6 0 0 1-6-6 z" fill="{c}"/>
</svg>'''
open(os.path.join(ICONS,"logo.svg"),"w").write(logo.format(c="#ffffff"))
open(os.path.join(ICONS,"logo-dark.svg"),"w").write(logo.format(c="#1c1c22"))
print("icons done")
