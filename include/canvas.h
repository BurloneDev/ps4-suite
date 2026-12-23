// Dibujo por software sobre un buffer de 32 bits, con fuente embebida.
#pragma once
#include <stdint.h>
#include <string>

struct Glyph { uint32_t code, offset; int16_t w, h, x, y, advance; };
struct Font { const uint8_t *pixels; const Glyph *glyphs; int count; int lineHeight; };
extern const Font kFontSmall, kFontStrong, kFontMedium, kFontTitle;
extern const Font kFontBig, kFontHuge; // solo cifras
extern const Font kFontIcons;          // botones del mando: X O S T D

struct Color { uint8_t r, g, b; };

class Canvas {
public:
    static constexpr int kWidth = 1920, kHeight = 1080;
    // pitch: pixeles por fila.
    Canvas(uint32_t *pixels, int pitch) : px_(pixels), pitch_(pitch) {}
    void clear(Color c) { rect(0, 0, kWidth, kHeight, c); }
    void rect(int x, int y, int w, int h, Color c);
    // Esquinas suavizadas sobre lo ya pintado.
    void round(int x, int y, int w, int h, int radius, Color c);
    // Tramo vertical de un pixel de ancho con extremos suavizados, para lineas.
    void column(int x, float top, float bottom, Color c);
    void dim(); // oscurece todo, para destacar un aviso
    static int width(const std::string &utf8, const Font &f);
    // Dibuja sobre el color bg; devuelve la x final.
    int text(int x, int y, const std::string &utf8, const Font &f, Color fg, Color bg);
    // Recorta con "…" si no cabe en maxWidth.
    int textFit(int x, int y, int maxWidth, const std::string &utf8, const Font &f, Color fg,
                Color bg);
    // Reparte por palabras en varias lineas; la ultima se recorta.
    void textWrap(int x, int y, int maxWidth, int maxLines, const std::string &utf8,
                  const Font &f, Color fg, Color bg);
private:
    uint32_t *px_;
    int pitch_;
};
