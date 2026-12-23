"""Genera src/font_data.cpp: fuente Inter suavizada y botones del mando.

Uso: python3 tools/make_font.py carpeta_con_Inter_otf src/font_data.cpp
"""
import sys
from PIL import Image, ImageDraw, ImageFont

folder, out = sys.argv[1], sys.argv[2]
chars = [chr(c) for c in range(32, 127)] + [chr(c) for c in range(0xA1, 0x100) if c != 0xAD] + list("…™")
lines = ['// Generado por tools/make_font.py. Inter (SIL OFL 1.1, third_party/Inter-LICENSE.txt).',
         '#include "canvas.h"', '']


def write(name, glyphs, data, height):
    lines.append(f"static const uint8_t {name}_px[] = {{")
    for i in range(0, len(data), 32):
        lines.append(",".join(map(str, data[i:i + 32])) + ",")
    lines.append("};")
    lines.append(f"static const Glyph {name}_glyphs[] = {{")
    lines.extend("{%d,%d,%d,%d,%d,%d,%d}," % g for g in glyphs)
    lines.append("};")
    lines.append(f"extern const Font kFont{name} = {{{name}_px, {name}_glyphs, {len(glyphs)}, {height}}};\n")


def emit(name, face, size, charset):
    f = ImageFont.truetype(f"{folder}/{face}.otf", size)
    asc, desc = f.getmetrics()
    # Todas las cifras ocupan lo mismo, para que no salten al cambiar.
    digit = max(round(f.getlength(d)) for d in "0123456789")
    data, glyphs = bytearray(), []
    for ch in sorted(set(charset)):
        x0, y0, x1, y1 = f.getbbox(ch)
        w, h = max(0, x1 - x0), max(0, y1 - y0)
        advance = round(f.getlength(ch))
        shift = 0
        if ch.isascii() and ch.isdigit():
            shift, advance = (digit - advance) // 2, digit
        glyphs.append((ord(ch), len(data), w, h, x0 + shift, y0, advance))
        if w and h:
            im = Image.new("L", (w, h), 0)
            ImageDraw.Draw(im).text((-x0, -y0), ch, font=f, fill=255)
            data += im.tobytes()
    write(name, glyphs, data, asc + desc)


def emit_icons(size=38):
    """X, O, S (cuadrado), T (triangulo) y D (cruceta), cada uno en su circulo."""
    k = 8
    n = size * k
    data, glyphs = bytearray(), []
    for ch in "DOSTX":
        im = Image.new("L", (n, n), 0)
        d = ImageDraw.Draw(im)
        c, r, w = n / 2, n * 0.23, int(n * 0.085)
        if ch == "X":
            for s in (1, -1):
                d.line([(c - r, c - s * r), (c + r, c + s * r)], fill=255, width=w)
        elif ch == "O":
            q = r * 1.15
            d.ellipse([c - q, c - q, c + q, c + q], outline=255, width=w)
        elif ch == "S":
            d.rectangle([c - r, c - r, c + r, c + r], outline=255, width=w)
        elif ch == "T":
            p = [(c, c - r * 1.25), (c + r * 1.2, c + r * 0.85), (c - r * 1.2, c + r * 0.85)]
            d.line(p + p[:2], fill=255, width=w, joint="curve")
        else:
            a, b = n * 0.29, n * 0.1
            d.rectangle([c - a, c - b, c + a, c + b], fill=255)
            d.rectangle([c - b, c - a, c + b, c + a], fill=255)
        glyphs.append((ord(ch), len(data), size, size, 0, 0, size))
        data += im.resize((size, size), Image.LANCZOS).tobytes()
    write("Icons", glyphs, data, size)


emit("Small", "Inter-Medium", 27, chars)
emit("Strong", "Inter-SemiBold", 27, chars)
emit("Medium", "Inter-SemiBold", 36, chars)
emit("Title", "InterDisplay-Bold", 50, chars)
emit("Big", "InterDisplay-Bold", 92, "0123456789,- ")
emit("Huge", "InterDisplay-Bold", 200, "0123456789-")
emit_icons()
open(out, "w").write("\n".join(lines))
