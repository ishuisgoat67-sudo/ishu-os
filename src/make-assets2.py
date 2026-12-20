#!/usr/bin/env python3
"""Ishu OS v2 assets: liquid wallpapers + gloss icons. Original artwork."""
from PIL import Image, ImageDraw, ImageFilter
import math, os, random

ROOT = "rootfs"  # build rootfs, generated locally
ISHU = os.path.join(ROOT, "usr/share/ishu")
ICONS = os.path.join(ISHU, "icons")
os.makedirs(ICONS, exist_ok=True)
random.seed(7)

def wallpaper(name, base, blobs, arcs=True):
    W, H = 1920, 1200
    im = Image.new("RGB", (W, H), base)
    # vertical gradient
    d = ImageDraw.Draw(im)
    for y in range(H):
        t = y / H
        c = tuple(int(base[i] * (1 - 0.35 * t)) for i in range(3))
        d.line([(0, y), (W, y)], fill=c)
    # liquid blobs
    layer = Image.new("RGB", (W, H), (0, 0, 0))
    ld = ImageDraw.Draw(layer)
    for (x, y, r, col) in blobs:
        ld.ellipse([x - r, y - r, x + r, y + r], fill=col)
    layer = layer.filter(ImageFilter.GaussianBlur(180))
    im = Image.blend(im, Image.blend(im, layer, 0.85), 0.75)
    # glass ribbons
    ov = Image.new("RGBA", (W, H), (0, 0, 0, 0))
    od = ImageDraw.Draw(ov)
    if arcs:
        for i in range(6):
            r = 420 + i * 130
            od.arc([W - r, H - r * 0.72, W + r * 0.4, H + r * 0.72], 90, 210,
                   fill=(255, 255, 255, 26 - i * 3), width=2)
        for i in range(4):
            r = 300 + i * 150
            od.arc([-r * 0.5, -r * 0.6, r, r * 0.7], 0, 130,
                   fill=(255, 255, 255, 18 - i * 3), width=2)
    # soft highlight sweep
    hl = Image.new("RGBA", (W, H), (0, 0, 0, 0))
    hd = ImageDraw.Draw(hl)
    hd.polygon([(0, H * 0.55), (W * 0.7, 0), (W, 0), (W * 0.35, H)], fill=(255, 255, 255, 14))
    hl = hl.filter(ImageFilter.GaussianBlur(90))
    im = Image.alpha_composite(im.convert("RGBA"), hl)
    im = Image.alpha_composite(im, ov).convert("RGB")
    im.save(os.path.join(ISHU, name + ".png"), optimize=True)
    im.resize((960, 600)).filter(ImageFilter.GaussianBlur(18)).save(
        os.path.join(ISHU, name + "-blur.png"), optimize=True)
    print(name, os.path.getsize(os.path.join(ISHU, name + ".png")) // 1024, "KB")

wallpaper("wallpaper-dark", (16, 18, 38),
          [(1500, 260, 620, (110, 60, 220)), (420, 980, 560, (10, 110, 210)),
           (1050, 760, 420, (150, 40, 170)), (250, 220, 340, (30, 60, 160))])
wallpaper("wallpaper-light", (214, 226, 248),
          [(1500, 240, 600, (170, 190, 255)), (400, 1000, 540, (150, 220, 240)),
           (1100, 780, 420, (240, 190, 230)), (280, 240, 320, (200, 215, 255))])
wallpaper("wallpaper-aurora", (8, 26, 30),
          [(1450, 300, 600, (0, 190, 150)), (420, 980, 560, (0, 120, 200)),
           (1050, 720, 400, (60, 220, 170)), (300, 200, 320, (20, 90, 140))])
wallpaper("wallpaper-sunset", (34, 16, 40),
          [(1500, 300, 620, (240, 110, 70)), (420, 1000, 560, (190, 60, 130)),
           (1080, 760, 420, (250, 170, 80)), (280, 220, 330, (120, 60, 180))])
# login blur = dark blur copy name expected by shell fallback
import shutil
shutil.copy(os.path.join(ISHU, "wallpaper-dark-blur.png"), os.path.join(ISHU, "wallpaper-blur.png"))

# ---------- gloss icons ----------
def base(c1, c2):
    S = 256
    im = Image.new("RGBA", (S, S), (0, 0, 0, 0))
    grad = Image.new("RGBA", (S, S))
    gd = ImageDraw.Draw(grad)
    for y in range(S):
        t = y / (S - 1)
        c = tuple(int(c1[i] + (c2[i] - c1[i]) * t) for i in range(3)) + (255,)
        gd.line([(0, y), (S, y)], fill=c)
    # diagonal sheen
    sheen = Image.new("RGBA", (S, S), (0, 0, 0, 0))
    sd = ImageDraw.Draw(sheen)
    sd.polygon([(0, 0), (S * 0.75, 0), (S * 0.3, S), (0, S)], fill=(255, 255, 255, 34))
    sheen = sheen.filter(ImageFilter.GaussianBlur(28))
    grad = Image.alpha_composite(grad, sheen)
    mask = Image.new("L", (S, S), 0)
    ImageDraw.Draw(mask).rounded_rectangle([10, 10, 246, 246], radius=58, fill=255)
    grad.putalpha(mask)
    # top glass highlight + rim
    d = ImageDraw.Draw(grad)
    d.rounded_rectangle([10, 10, 246, 246], radius=58, outline=(255, 255, 255, 90), width=2)
    hl = Image.new("RGBA", (S, S), (0, 0, 0, 0))
    ImageDraw.Draw(hl).ellipse([30, -70, 226, 90], fill=(255, 255, 255, 46))
    hl = hl.filter(ImageFilter.GaussianBlur(16))
    hl.putalpha(Image.composite(hl.split()[3], Image.new("L", (S, S), 0), mask))
    grad = Image.alpha_composite(grad, hl)
    return grad, ImageDraw.Draw(grad)

W = (255, 255, 255, 255)
def save(name, im):
    im.save(os.path.join(ICONS, name + ".png")); print("icon", name)

im, d = base((92, 196, 255), (16, 110, 235))
d.rounded_rectangle([50, 96, 206, 198], radius=18, fill=W)
d.rounded_rectangle([50, 74, 122, 108], radius=14, fill=W)
d.rounded_rectangle([50, 118, 206, 198], radius=18, fill=(196, 228, 255, 255))
d.rounded_rectangle([50, 118, 206, 140], radius=10, fill=(226, 243, 255, 255)); save("files", im)

im, d = base((150, 150, 175), (80, 80, 104))
cols = [(255,255,255,255)] * 9
for i in range(9):
    x = 56 + (i % 3) * 54; y = 56 + (i // 3) * 54
    d.rounded_rectangle([x, y, x + 40, y + 40], radius=12, fill=cols[i])
save("apps", im)

im, d = base((64, 222, 110), (14, 150, 66))
d.polygon([(64, 104), (192, 104), (180, 206), (76, 206)], fill=W)
d.arc([90, 56, 166, 132], 180, 360, fill=W, width=17)
d.ellipse([112, 140, 144, 172], fill=(64, 222, 110, 255)); save("store", im)

im, d = base((255, 220, 60), (246, 160, 30))
d.rounded_rectangle([66, 50, 190, 214], radius=22, fill=W)
for i in range(4):
    d.rounded_rectangle([90, 88 + i * 29, 166, 101 + i * 29], radius=6, fill=(205, 205, 216, 255))
save("notes", im)

im, d = base((66, 66, 80), (18, 18, 26))
d.line([(70, 82), (118, 128), (70, 174)], fill=(64, 222, 110, 255), width=21, joint="curve")
d.rounded_rectangle([132, 158, 190, 176], radius=9, fill=W); save("terminal", im)

im, d = base((186, 186, 200), (104, 104, 122))
for a in range(0, 360, 45):
    x = 128 + 64 * math.cos(math.radians(a)); y = 128 + 64 * math.sin(math.radians(a))
    d.rounded_rectangle([x - 14, y - 14, x + 14, y + 14], radius=9, fill=W)
d.ellipse([86, 86, 170, 170], fill=W); d.ellipse([110, 110, 146, 146], fill=(104, 104, 122, 255))
save("settings", im)

im, d = base((240, 240, 246), (190, 190, 204))
d.polygon([(78, 98), (178, 98), (168, 214), (88, 214)], fill=(140, 140, 160, 255))
for x in (108, 128, 148):
    d.line([(x, 118), (x - 3, 196)], fill=(240, 240, 246, 255), width=7)
d.rounded_rectangle([62, 76, 194, 96], radius=9, fill=(104, 104, 122, 255))
d.rounded_rectangle([106, 54, 150, 78], radius=9, fill=(104, 104, 122, 255)); save("trash", im)

im, d = base((255, 120, 90), (220, 50, 80))  # tasks: pulse graph
pts = [(52, 150), (92, 150), (112, 92), (138, 188), (158, 128), (176, 150), (206, 150)]
d.line(pts, fill=W, width=17, joint="curve")
for (x, y) in pts[2:5]:
    d.ellipse([x - 11, y - 11, x + 11, y + 11], fill=W)
save("tasks", im)

im, d = base((70, 70, 86), (30, 30, 42))  # calculator
d.rounded_rectangle([62, 58, 194, 108], radius=14, fill=(120, 230, 170, 255))
for r in range(3):
    for c in range(4):
        x = 66 + c * 34; y = 126 + r * 30
        col = (255, 159, 10, 255) if c == 3 else W
        d.ellipse([x, y, x + 24, y + 24], fill=col)
save("calc", im)

im, d = base((30, 30, 44), (12, 12, 22))  # clock
d.ellipse([48, 48, 208, 208], fill=W)
d.line([(128, 128), (128, 82)], fill=(30, 30, 44, 255), width=15)
d.line([(128, 128), (164, 146)], fill=(255, 120, 60, 255), width=13)
d.ellipse([118, 118, 138, 138], fill=(30, 30, 44, 255)); save("clock", im)

im, d = base((120, 90, 255), (70, 50, 200))  # viewer
d.rounded_rectangle([52, 66, 204, 190], radius=18, fill=W)
d.ellipse([76, 88, 112, 124], fill=(255, 200, 60, 255))
d.polygon([(58, 184), (116, 122), (152, 158), (176, 134), (198, 184)], fill=(90, 200, 140, 255))
save("viewer", im)

for name, col in [("logo", W), ("logo-dark", (28, 28, 36, 255))]:
    im = Image.new("RGBA", (256, 256), (0, 0, 0, 0)); d = ImageDraw.Draw(im)
    d.ellipse([98, 20, 158, 80], fill=col)
    d.rounded_rectangle([74, 102, 182, 238], radius=54, fill=col)
    px = im.load()
    for y in range(138, 239):
        for x in range(110, 147):
            if (x - 128) ** 2 + (y - 154) ** 2 < 324 or y >= 154:
                px[x, y] = (0, 0, 0, 0)
    save(name, im)

# boot image: black, white logo, thin bar
boot = Image.new("RGB", (1024, 768), (0, 0, 0))
logo = Image.open(os.path.join(ICONS, "logo.png")).resize((150, 150))
boot.paste(logo, ((1024 - 150) // 2, 250), logo)
bd = ImageDraw.Draw(boot)
bd.rounded_rectangle([412, 452, 612, 458], radius=3, fill=(70, 70, 80))
bd.rounded_rectangle([412, 452, 512, 458], radius=3, fill=(255, 255, 255))
boot.save(os.path.join(ISHU, "boot.png"), optimize=True)
print("boot ok")

# tiny sounds (sine pops)
import wave, struct
os.makedirs(os.path.join(ISHU, "sounds"), exist_ok=True)
def tone(name, freqs, dur=0.16):
    sr = 22050; frames = b""
    for f in freqs:
        n = int(sr * dur / len(freqs))
        for i in range(n):
            env = math.sin(math.pi * i / n)
            frames += struct.pack("<h", int(9000 * env * math.sin(2 * math.pi * f * i / sr)))
    w = wave.open(os.path.join(ISHU, "sounds", name + ".wav"), "wb")
    w.setnchannels(1); w.setsampwidth(2); w.setframerate(sr); w.writeframes(frames); w.close()
tone("pop", [880], 0.09); tone("login", [523, 784, 1046], 0.42); tone("error", [220, 196], 0.22)
print("sounds ok")
