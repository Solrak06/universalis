# Dibuja universalis.ico: un observatorio de noche. python icono.py  (hace falta Pillow)
import math
import os
from PIL import Image, ImageDraw

K = 4  # se dibuja a cuatro veces el tamano y se reduce


def fondo(t, arriba, abajo):
    tira = Image.new("RGBA", (1, t))
    for y in range(t):
        q = y / t
        tira.putpixel((0, y), tuple(int(a + (b - a) * q) for a, b in zip(arriba, abajo)) + (255,))
    return tira.resize((t, t))


def dibujar(n):
    t = n * K
    u = t / 100.0
    im = fondo(t, (27, 25, 78), (99, 101, 242))
    d = ImageDraw.Draw(im)
    chico = n <= 24
    marfil, noche, suelo = (246, 241, 226, 255), (27, 25, 78, 255), (19, 17, 58, 255)
    # Suelo, cuerpo y cupula
    cx, r, base = 44, 28, 62
    d.rectangle((0, 86 * u, t, t), fill=suelo)
    d.rectangle(((cx - r + 4) * u, base * u, (cx + r - 4) * u, 86 * u), fill=marfil)
    d.pieslice(((cx - r) * u, (base - r) * u, (cx + r) * u, (base + r) * u), 180, 360, fill=marfil)
    d.rectangle(((cx - r - 1.5) * u, (base - 2) * u, (cx + r + 1.5) * u, (base + 3.5) * u), fill=marfil)
    if not chico:
        d.rectangle(((cx - r + 4) * u, (base + 3.5) * u, (cx + r - 4) * u, (base + 6) * u), fill=(206, 200, 226, 255))
        d.rounded_rectangle(((cx - 5) * u, 74 * u, (cx + 5) * u, 92 * u), radius=5 * u, fill=noche)
        d.rectangle(((cx - 6) * u, 86 * u, (cx + 6) * u, 94 * u), fill=suelo)
    # La abertura mira hacia las estrellas
    a = math.radians(-52)
    px, py = math.cos(a), math.sin(a)
    ancho = 6.0 if chico else 5.0
    nx, ny = -py * ancho, px * ancho
    ox, oy = cx + px * 7, base + py * 7 - 1
    ex, ey = cx + px * (r + 3), base + py * (r + 3)
    d.polygon([((ox + nx) * u, (oy + ny) * u), ((ex + nx) * u, (ey + ny) * u), ((ex - nx) * u, (ey - ny) * u), ((ox - nx) * u, (oy - ny) * u)], fill=(52, 49, 140, 255))
    # Constelacion
    e = [(63, 14, 3.0), (77, 24, 5.4), (89, 13, 2.6)] if not chico else [(76, 22, 8.0)]
    for p, q in zip(e, e[1:]):
        d.line((p[0] * u, p[1] * u, q[0] * u, q[1] * u), fill=(196, 194, 240, 255), width=max(1, int(1.3 * u)))
    for x, y, s in e:
        d.ellipse(((x - s) * u, (y - s) * u, (x + s) * u, (y + s) * u), fill=(255, 226, 150, 255) if s > 5 else marfil)
    mascara = Image.new("L", (t, t), 0)
    ImageDraw.Draw(mascara).rounded_rectangle((0, 0, t - 1, t - 1), radius=23 * u, fill=255)
    im.putalpha(mascara)
    return im.resize((n, n), Image.LANCZOS)


if __name__ == "__main__":
    aqui = os.path.dirname(os.path.abspath(__file__))
    medidas = [256, 128, 64, 48, 40, 32, 24, 20, 16]
    v = [dibujar(n) for n in medidas]
    v[0].save(os.path.join(aqui, "..", "universalis.ico"), format="ICO", sizes=[(n, n) for n in medidas], append_images=v[1:])
    dibujar(512).save(os.path.join(aqui, "universalis.png"))
