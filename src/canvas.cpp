#include "canvas.h"

#include <algorithm>
#include <cmath>

namespace {

// La ventana de SDL2 en la PS4 muestra el rojo en el byte bajo, aunque su
// superficie se declare RGB888 (comprobado en consola con la 1.00).
uint32_t pack(Color c) {
    return 0x80000000u | (uint32_t(c.b) << 16) | (uint32_t(c.g) << 8) | c.r;
}

Color unpack(uint32_t p) { return {uint8_t(p), uint8_t(p >> 8), uint8_t(p >> 16)}; }

Color mix(Color fg, Color bg, int a) {
    auto one = [a](int f, int b) { return uint8_t((f * a + b * (255 - a)) / 255); };
    return {one(fg.r, bg.r), one(fg.g, bg.g), one(fg.b, bg.b)};
}

// Decodifica UTF-8 y avanza i. Lo invalido se devuelve como 0.
uint32_t nextCode(const std::string &s, size_t &i) {
    const uint8_t a = static_cast<uint8_t>(s[i++]);
    if (a < 0x80)
        return a;
    const int extra = a >= 0xF0 ? 3 : a >= 0xE0 ? 2 : a >= 0xC0 ? 1 : 0;
    if (!extra)
        return 0;
    uint32_t code = a & (0x3F >> extra);
    for (int k = 0; k < extra; k++, i++) {
        if (i >= s.size() || (static_cast<uint8_t>(s[i]) & 0xC0) != 0x80)
            return 0;
        code = (code << 6) | (static_cast<uint8_t>(s[i]) & 0x3F);
    }
    if (code == 0x2018 || code == 0x2019)
        return '\'';
    if (code == 0x201C || code == 0x201D)
        return '"';
    return code == 0x2013 || code == 0x2014 ? '-' : code;
}

const Glyph *find(const Font &f, uint32_t code) {
    const Glyph *end = f.glyphs + f.count;
    const Glyph *g = std::lower_bound(f.glyphs, end, code,
                                      [](const Glyph &a, uint32_t c) { return a.code < c; });
    return g != end && g->code == code ? g : nullptr;
}

std::string fit(const std::string &s, int maxWidth, const Font &f) {
    if (Canvas::width(s, f) <= maxWidth)
        return s;
    std::string cut = s;
    do {
        while (!cut.empty() && (static_cast<uint8_t>(cut.back()) & 0xC0) == 0x80)
            cut.pop_back();
        if (!cut.empty())
            cut.pop_back();
    } while (!cut.empty() && Canvas::width(cut + "…", f) > maxWidth);
    return cut + "…";
}

} // namespace

void Canvas::rect(int x, int y, int w, int h, Color c) {
    const int x0 = std::max(x, 0), y0 = std::max(y, 0);
    const int x1 = std::min(x + w, kWidth), y1 = std::min(y + h, kHeight);
    const uint32_t v = pack(c);
    if (x0 >= x1)
        return;
    for (int py = y0; py < y1; py++)
        std::fill_n(px_ + py * pitch_ + x0, x1 - x0, v);
}

void Canvas::round(int x, int y, int w, int h, int radius, Color c) {
    const int r = std::min(radius, std::min(w, h) / 2);
    if (r <= 0 || x < 0 || y < 0 || x + w > kWidth || y + h > kHeight) {
        rect(x, y, w, h, c);
        return;
    }
    rect(x, y + r, w, h - 2 * r, c);
    for (int row = 0; row < r; row++) {
        const float dy = r - row - 0.5f;
        // Primera columna cubierta del todo; las anteriores se mezclan.
        int solid = 0;
        for (; solid < r; solid++) {
            const float dx = r - solid - 0.5f;
            const float cover = r - std::sqrt(dx * dx + dy * dy) + 0.5f;
            if (cover >= 1)
                break;
            if (cover <= 0)
                continue;
            const int a = static_cast<int>(cover * 255);
            for (const int py : {y + row, y + h - 1 - row})
                for (const int px : {x + solid, x + w - 1 - solid}) {
                    uint32_t &p = px_[py * pitch_ + px];
                    p = pack(mix(c, unpack(p), a));
                }
        }
        rect(x + solid, y + row, w - 2 * solid, 1, c);
        rect(x + solid, y + h - 1 - row, w - 2 * solid, 1, c);
    }
}

void Canvas::column(int x, float top, float bottom, Color c) {
    if (x < 0 || x >= kWidth)
        return;
    const int first = std::max(0, static_cast<int>(std::floor(top)));
    const int last = std::min(kHeight - 1, static_cast<int>(std::ceil(bottom)) - 1);
    for (int y = first; y <= last; y++) {
        const float cover = std::min(bottom, y + 1.0f) - std::max(top, static_cast<float>(y));
        uint32_t &p = px_[y * pitch_ + x];
        p = pack(mix(c, unpack(p), static_cast<int>(std::max(0.0f, cover) * 255)));
    }
}

void Canvas::dim() {
    for (int py = 0; py < kHeight; py++) {
        uint32_t *row = px_ + py * pitch_;
        for (int px = 0; px < kWidth; px++)
            row[px] = 0x80000000u | ((row[px] >> 2) & 0x3F3F3Fu);
    }
}

int Canvas::width(const std::string &s, const Font &f) {
    int w = 0;
    for (size_t i = 0; i < s.size();)
        if (const Glyph *g = find(f, nextCode(s, i)))
            w += g->advance;
    return w;
}

int Canvas::text(int x, int y, const std::string &s, const Font &f, Color fg, Color bg) {
    const uint32_t solid = pack(fg);
    for (size_t i = 0; i < s.size();) {
        const Glyph *g = find(f, nextCode(s, i));
        if (!g)
            continue;
        const uint8_t *src = f.pixels + g->offset;
        for (int gy = 0; gy < g->h; gy++) {
            for (int gx = 0; gx < g->w; gx++) {
                const int a = src[gy * g->w + gx];
                const int px = x + g->x + gx, py = y + g->y + gy;
                if (!a || px < 0 || py < 0 || px >= kWidth || py >= kHeight)
                    continue;
                px_[py * pitch_ + px] = a == 255 ? solid : pack(mix(fg, bg, a));
            }
        }
        x += g->advance;
    }
    return x;
}

int Canvas::textFit(int x, int y, int maxWidth, const std::string &s, const Font &f, Color fg,
                    Color bg) {
    return text(x, y, fit(s, maxWidth, f), f, fg, bg);
}

void Canvas::textWrap(int x, int y, int maxWidth, int maxLines, const std::string &s,
                      const Font &f, Color fg, Color bg) {
    size_t start = 0;
    for (int line = 0; line < maxLines && start < s.size(); line++, y += f.lineHeight) {
        size_t end = start;
        while (line + 1 < maxLines && end < s.size()) {
            const size_t next = std::min(s.find(' ', end + 1), s.size());
            if (width(s.substr(start, next - start), f) > maxWidth)
                break;
            end = next;
        }
        if (end == start) // ultima linea, o una palabra mas larga que la linea
            end = s.size();
        textFit(x, y, maxWidth, s.substr(start, end - start), f, fg, bg);
        start = end;
        while (start < s.size() && s[start] == ' ')
            start++;
    }
}
