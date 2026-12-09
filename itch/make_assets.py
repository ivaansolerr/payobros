"""Genera las imágenes de la página de itch.io con los assets del propio juego.
Uso (desde la raíz del repo):  python itch/make_assets.py
"""
from PIL import Image, ImageDraw, ImageFont, ImageFilter
import os

UI = "src/assets/ui"
OUT = "itch/img"
FONT = f"{UI}/fonts/MayoFont.ttf"
BLUE = (10, 36, 176)
CREAM = (246, 239, 214)

def load(p): return Image.open(p).convert("RGBA")

def cover_fit(im, w, h):
    s = max(w / im.width, h / im.height)
    im = im.resize((round(im.width * s), round(im.height * s)), Image.LANCZOS)
    x, y = (im.width - w) // 2, (im.height - h) // 2
    return im.crop((x, y, x + w, y + h))

def shadow(im, off=(0, 8), blur=10, alpha=140):
    a = im.split()[3].point(lambda v: v * alpha // 255)
    sh = Image.new("RGBA", im.size, (0, 0, 0, 0)); sh.putalpha(a)
    pad = blur * 3
    canvas = Image.new("RGBA", (im.width + pad * 2, im.height + pad * 2), (0, 0, 0, 0))
    canvas.paste(sh, (pad + off[0], pad + off[1]), sh)
    canvas = canvas.filter(ImageFilter.GaussianBlur(blur))
    canvas.alpha_composite(im, (pad, pad))
    return canvas, pad

def paste_center(base, im, cx, cy):
    base.alpha_composite(im, (round(cx - im.width / 2), round(cy - im.height / 2)))

def vignette(im, strength=110):
    w, h = im.size
    m = Image.new("L", (w, h), 0)
    ImageDraw.Draw(m).ellipse((-w * .25, -h * .25, w * 1.25, h * 1.25), fill=255)
    m = m.filter(ImageFilter.GaussianBlur(min(w, h) * .18))
    dark = Image.new("RGBA", (w, h), (30, 12, 0, strength))
    inv = m.point(lambda v: 255 - v)
    dark.putalpha(inv.point(lambda v: v * strength // 255))
    im.alpha_composite(dark)

def sticker(text, size, w=None, fill=BLUE):
    """Etiqueta de papel con cinta, como los menús del juego."""
    tag = load(f"{UI}/paper_tag.png")
    f = ImageFont.truetype(FONT, size)
    tw = ImageDraw.Draw(Image.new("L", (1, 1))).textlength(text, font=f)
    w = w or int(tw + 80)
    tag = tag.resize((w, int(tag.height * w / 372 * 1.0) if w < 372 else tag.height), Image.LANCZOS) if w != 372 else tag
    d = ImageDraw.Draw(tag)
    d.text((tag.width / 2, tag.height / 2 + 1), text, font=f, fill=fill, anchor="mm")
    return tag

table = load(f"{UI}/table_bg.png")
blur = load(f"{UI}/table_bg_blur.png")
logo = load(f"{UI}/logo_mayobros.png")
mayo = load("src/assets/characters/mayo/mayo_portrait.png")
ketchup = load("src/assets/characters/ketchup/ketchup_portrait.png")

# ---------- Portada 630x500 ----------
W, H = 630, 500
cv = cover_fit(table, W, H); vignette(cv, 120)
lg = logo.resize((560, round(logo.height * 560 / logo.width)), Image.LANCZOS)
lg_s, p = shadow(lg, (0, 8), 9, 170)
for im, cx in ((mayo, 150), (ketchup, W - 150)):
    h = 300; r = im.resize((round(im.width * h / im.height), h), Image.LANCZOS)
    s, _ = shadow(r, (0, 10), 10, 150)
    paste_center(cv, s, cx, H - 20 - h / 2 + 4)
paste_center(cv, lg_s, W / 2, 140)
cv.convert("RGB").save(f"{OUT}/cover.png", optimize=True)

# ---------- Banner 1280x320 (cabecera de la página) ----------
BW, BH = 1280, 320
bn = cover_fit(table, BW, BH); vignette(bn, 120)
lg2 = logo.resize((560, round(logo.height * 560 / logo.width)), Image.LANCZOS)
s2, _ = shadow(lg2, (0, 8), 9, 170)
paste_center(bn, s2, BW / 2, BH / 2 + 4)
for im, cx in ((mayo, 250), (ketchup, BW - 250)):
    h = 290; r = im.resize((round(im.width * h / im.height), h), Image.LANCZOS)
    s, _ = shadow(r, (0, 10), 10, 150)
    paste_center(bn, s, cx, BH - h / 2 + 18)
bn.convert("RGB").save(f"{OUT}/banner.jpg", quality=90)

# ---------- Fondo de página (madera desenfocada) ----------
# 2560x1440: cubre pantallas anchas sin que itch.io repita la imagen en mosaico
bg = cover_fit(blur, 2560, 1440).convert("RGB")
bg.save(f"{OUT}/background.jpg", quality=80)

# ---------- Logo suelto con sombra para la descripción ----------
lg3 = logo.resize((600, round(logo.height * 600 / logo.width)), Image.LANCZOS)
lg3.save(f"{OUT}/logo.png", optimize=True)

print("ok", sorted(os.listdir(OUT)))
