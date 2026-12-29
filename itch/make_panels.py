"""Paneles ilustrados para la descripción de itch.io (no requieren CSS).
Uso (desde la raíz del repo):  python itch/make_panels.py
"""
from PIL import Image, ImageDraw, ImageFont, ImageFilter

UI = "src/assets/ui"; OUT = "itch/img"
FONT = f"{UI}/fonts/MayoFont.ttf"
BLUE = (10, 36, 176); RED = (200, 40, 30); INK = (43, 26, 12)
PAPER = (249, 243, 226); EDGE = (205, 187, 157); CREAM = (240, 232, 200)
SS = 2  # supermuestreo para bordes suaves

def F(sz): return ImageFont.truetype(FONT, sz * SS)
def load(p): return Image.open(p).convert("RGBA")

class Canvas:
    def __init__(self, w, h):
        self.w, self.h = w, h
        self.im = Image.new("RGBA", (w * SS, h * SS), (0, 0, 0, 0))
        self.d = ImageDraw.Draw(self.im)
    def rr(self, box, r, fill=None, outline=None, width=0):
        self.d.rounded_rectangle([v * SS for v in box], r * SS, fill=fill, outline=outline, width=width * SS)
    def text(self, xy, s, sz, fill=INK, anchor="la"):
        self.d.text((xy[0] * SS, xy[1] * SS), s, font=F(sz), fill=fill, anchor=anchor)
    def tw(self, s, sz): return self.d.textlength(s, font=F(sz)) / SS
    def paste(self, im, xy, size=None):
        if size: im = im.resize((round(size[0] * SS), round(size[1] * SS)), Image.LANCZOS)
        else: im = im.resize((im.width * SS, im.height * SS), Image.LANCZOS)
        self.im.alpha_composite(im, (round(xy[0] * SS), round(xy[1] * SS)))
    def done(self, name):
        out = self.im.resize((self.w, self.h), Image.LANCZOS)
        out.save(f"{OUT}/{name}.png", optimize=True); print(name, out.size)

def sheet(w, h):
    """Hoja de papel con cuaderno, borde y cinta, sobre fondo transparente."""
    c = Canvas(w, h)
    sh = Image.new("RGBA", c.im.size, (0, 0, 0, 0)); sd = ImageDraw.Draw(sh)
    sd.rounded_rectangle([14 * SS, 18 * SS, (w - 10) * SS, (h - 4) * SS], 26 * SS, fill=(40, 14, 0, 120))
    sh = sh.filter(ImageFilter.GaussianBlur(10 * SS)); c.im.alpha_composite(sh)
    c.d = ImageDraw.Draw(c.im)
    c.rr((8, 8, w - 16, h - 14), 24, fill=PAPER, outline=EDGE, width=4)
    y = 78
    while y < h - 40:
        c.d.line([(26 * SS, y * SS), ((w - 34) * SS, y * SS)], fill=(150, 175, 230, 70), width=SS); y += 32
    tape = load(f"{UI}/tape.png")
    c.paste(tape, (w * .12, -2), (110, 46)); c.paste(tape.rotate(6, expand=True), (w * .72, -4), (110, 46))
    return c

def title(c, text, x=34, y=26):
    sp = load(f"{UI}/splat_0.png"); f = F(34)
    tw = c.tw(text, 34); W = int(tw + 110); H = int(W * sp.height / sp.width)
    c.paste(sp, (x, y), (W, max(H, 70)))
    c.text((x + W / 2, y + max(H, 70) / 2 - 2), text, 34, BLUE, "mm")
    return y + max(H, 70)

def keycap(c, x, y, label, sz=22, h=40):
    w = max(h, c.tw(label, sz) + 26)
    c.rr((x, y + 4, x + w, y + h + 4), 9, fill=(6, 24, 128))
    c.rr((x, y, x + w, y + h), 9, fill=BLUE)
    if label in ("←", "→", "↑", "↓"):
        cx, cy, s = x + w / 2, y + h / 2, 9
        pts = {"←": [(cx + s, cy - s), (cx - s, cy), (cx + s, cy + s)], "→": [(cx - s, cy - s), (cx + s, cy), (cx - s, cy + s)],
               "↑": [(cx - s, cy + s), (cx, cy - s), (cx + s, cy + s)], "↓": [(cx - s, cy - s), (cx, cy + s), (cx + s, cy - s)]}[label]
        c.d.polygon([(px * SS, py * SS) for px, py in pts], fill=CREAM)
    else:
        c.text((x + w / 2, y + h / 2 - 1), label, sz, CREAM, "mm")
    return x + w

def keys(c, x, y, labels, sep="/"):
    for i, l in enumerate(labels):
        if i: c.text((x + 8, y + 20), sep, 22, INK, "mm"); x += 18
        x = keycap(c, x, y, l) 
    return x

# ======================= CONTROLES =======================
W, H = 900, 830
c = sheet(W, H); title(c, "CONTROLES")
def head(x, y, s, col=RED): c.text((x, y), s, 19, col)
cx = [44, 300, 610]
y0 = 142
head(cx[0], y0, "ACCIÓN"); head(cx[1], y0, "JUGADOR 1 (ROJO)"); head(cx[2], y0, "JUGADOR 2 (AZUL)", BLUE)
def hline(y): c.d.line([(40 * SS, y * SS), ((W - 50) * SS, y * SS)], fill=EDGE + (255,), width=3 * SS)
hline(y0 + 34)
rows = [("Moverse", ["A", "D"], ["←", "→"], "/"),
        ("Saltar", ["Espacio"], ["↑"], "/"),
        ("Trepar", ["W", "S"], ["Shift der.", "↓"], "/"),
        ("Disparar / atacar", ["Clic izq.", "E"], ["."], "o"),
        ("Recargar", ["R"], [","], "/"),
        ("Cambiar de arma", ["1", "2"], ["9", "0"], " ")]
y = y0 + 52
for name, p1, p2, sep in rows:
    c.text((cx[0], y + 20), name, 24, INK, "lm"); keys(c, cx[1], y, p1, sep); keys(c, cx[2], y, p2, sep); y += 64
y += 4; hline(y); y += 18
c.text((cx[0], y + 18), "En solitario:", 21, RED, "lm")
e = keys(c, cx[1] - 90, y - 2, ["1", "2", "3"], " "); c.text((e + 14, y + 18), "Recta · Rebotadora · Cuchillo", 20, INK, "lm"); y += 56
c.text((cx[0], y + 12), "Con 2 jugadores: J1 lleva Recta y Cuchillo, J2 lleva Rebotadora y Cuchillo.", 19, (110, 90, 60), "lm"); y += 34
c.text((cx[0], y + 12), "El arma dispara hacia donde mira el personaje.", 19, (110, 90, 60), "lm"); y += 38
hline(y); y += 18
c.text((cx[0], y + 20), "Pausa", 24, INK, "lm"); keycap(c, cx[1] - 90, y, "Esc")
c.text((cx[1] + 60, y + 20), "Volver al menú", 24, INK, "lm"); keycap(c, cx[2] + 40, y, "M")
c.done("panel_controles")

# ======================= ARSENAL =======================
W, H = 900, 640
c = sheet(W, H); title(c, "ARSENAL")
cards = [("1", "RECTA", "lanza-olivas", "Dispara una oliva en línea recta hacia donde mira el personaje.", "weapons/olive_blaster", "ammo/crate_olives", "aceitunas"),
         ("2", "REBOTADORA", "lanza-guisantes", "Los guisantes botan hasta 6 veces por suelo y paredes.", "weapons/pea_blaster", "ammo/crate_peas", "guisantes"),
         ("3", "CUCHILLO", "cuerpo a cuerpo", "No gasta munición ni se recarga. Para el cuerpo a cuerpo.", "weapons/cleaver_rest", None, "")]
cw, gap, x0, y0 = 262, 14, 36, 130
for i, (k, name, sub, desc, spr, crate, cname) in enumerate(cards):
    x = x0 + i * (cw + gap)
    c.rr((x, y0, x + cw, y0 + 405), 18, fill=(255, 253, 243), outline=EDGE, width=3)
    keycap(c, x + 14, y0 + 14, k, 24, 42)
    c.text((x + cw / 2, y0 + 105), "", 1)
    im = load(f"src/assets/{spr}.png"); s = min(200 / im.width, 110 / im.height)
    c.paste(im, (x + (cw - im.width * s) / 2, y0 + 60 + (110 - im.height * s) / 2), (im.width * s, im.height * s))
    c.text((x + cw / 2, y0 + 205), name, 26, BLUE, "mm")
    c.text((x + cw / 2, y0 + 233), sub, 18, RED, "mm")
    # descripción en dos/tres líneas
    words, line, ly = desc.split(), "", y0 + 262
    for w_ in words:
        t = (line + " " + w_).strip()
        if c.tw(t, 17) > cw - 36: c.text((x + cw / 2, ly), line, 17, INK, "mm"); line, ly = w_, ly + 23
        else: line = t
    c.text((x + cw / 2, ly), line, 17, INK, "mm")
    if crate:
        ci = load(f"src/assets/{crate}.png"); c.paste(ci, (x + 38, y0 + 345), (46, 46)); c.text((x + 96, y0 + 368), "Recarga: " + cname, 16, (110, 90, 60), "lm")
c.text((W / 2, y0 + 440), "1 jugador: las tres armas  ·  2 jugadores: J1: Recta y Cuchillo, J2: Rebotadora y Cuchillo", 18, (110, 90, 60), "mm")
c.done("panel_arsenal")

# ======================= ENEMIGOS =======================
W, H = 900, 520
c = sheet(W, H); title(c, "ENEMIGOS")
c.text((W / 2, 128), "La cocina está llena de comida con muy mal carácter", 22, INK, "mm")
for i, (spr, name, desc) in enumerate([("enemies/ribs_body", "COSTILLAS FURIOSAS", "Lo peor de la parrilla."),
                                         ("enemies/meatball_idle", "ALBÓNDIGA ANDARINA", "Lleva casco y pistola.")]):
    x = 40 + i * 420
    c.rr((x, 156, x + 400, 360), 18, fill=(255, 253, 243), outline=EDGE, width=3)
    im = load(f"src/assets/{spr}.png"); s = min(210 / im.width, 130 / im.height)
    c.paste(im, (x + 200 - im.width * s / 2, 170), (im.width * s, im.height * s))
    c.text((x + 200, 318), name, 24, BLUE, "mm"); c.text((x + 200, 345), desc, 17, (110, 90, 60), "mm")
for i, (t, d) in enumerate([("CUERPO A CUERPO", "Te persigue y te hace daño al tocarte."), ("A DISTANCIA", "Te persigue y además te dispara.")]):
    x = 40 + i * 420
    c.rr((x, 380, x + 400, 480), 16, fill=CREAM, outline=EDGE, width=3)
    c.text((x + 200, 413), t, 22, RED, "mm"); c.text((x + 200, 447), d, 18, INK, "mm")
c.done("panel_enemigos")
