#include "ui.h"

#include <stdio.h>
#include <string.h>
#include <algorithm>
#include "ui_common.h"

namespace {
constexpr int kIcon = 38; // alto de los botones, como kFontIcons

bool isSymbol(const char *name) { return name[1] == '\0'; }

Color symbolColor(char name) {
    return name == 'X' ? kAccent : name == 'O' ? kRed : name == 'S' ? kPink : name == 'T' ? kGreen : kText;
}

Color tint(Color c, Color bg) { // color suave para el fondo de una etiqueta
    auto one = [](int a, int b) { return uint8_t((a * 2 + b * 9) / 11); };
    return {one(c.r, bg.r), one(c.g, bg.g), one(c.b, bg.b)};
}
} // namespace

int firstRow(int selected, int count, int rows) {
    return std::max(0, std::min(selected - rows / 2, count - rows));
}

void scrollBar(Canvas &c, int x, int y, int h, int first, int rows, int count) {
    if (count <= rows)
        return;
    c.round(x, y, 6, h, 3, kChip);
    c.round(x, y + h * first / count, 6, std::max(20, h * rows / count), 3, kFaint);
}

Color toneColor(perf::Tone t) {
    return t == perf::Tone::Good ? kGreen : t == perf::Tone::Warning ? kYellow
         : t == perf::Tone::Bad ? kRed : kText;
}

Color temperatureColor(int t) { return t < 65 ? kGreen : t < 75 ? kYellow : kRed; }

void card(Canvas &c, int x, int y, int w, int h, Color color) { c.round(x, y, w, h, kRadius, color); }

void accentCard(Canvas &c, int x, int y, int w, int h, Color accent, Color color) {
    card(c, x, y, w, h, color);
    c.round(x + 14, y + 24, 6, h - 48, 3, accent);
}

void row(Canvas &c, int x, int y, int w, int h, Color color, bool marked) {
    c.round(x, y, w, h, 12, color);
    if (marked)
        c.round(x + 8, y + h / 4, 5, h / 2, 2, kAccent);
}

void textRight(Canvas &c, int right, int y, const std::string &s, const Font &f, Color fg, Color bg) {
    c.text(right - Canvas::width(s, f), y, s, f, fg, bg);
}

void textCenter(Canvas &c, int x, int w, int y, const std::string &s, const Font &f, Color fg, Color bg) {
    c.text(x + (w - Canvas::width(s, f)) / 2, y, s, f, fg, bg);
}

void bar(Canvas &c, int x, int y, int w, int h, uint64_t part, uint64_t total, Color color) {
    c.round(x, y, w, h, h / 2, kTrack);
    const int filled = total ? static_cast<int>(double(w) * std::min(part, total) / total) : 0;
    if (filled > 0)
        c.round(x, y, std::max(filled, h), h, h / 2, color);
}

int badge(Canvas &c, int right, int y, const std::string &s, Color fg) {
    const int w = Canvas::width(s, kFontStrong) + 28, x = right - w;
    const Color bg = tint(fg, kPanel);
    c.round(x, y, w, 38, 19, bg);
    c.text(x + 14, y + 2, s, kFontStrong, fg, bg);
    return x;
}

void messageBar(Canvas &c, const std::string &text, Color color) {
    c.round(kLeft, 888, kWidth, 64, 14, kPanel);
    c.round(kLeft + 24, 912, 16, 16, 8, color);
    c.textFit(kLeft + 60, 903, kWidth - 84, text, kFontStrong, color, kPanel);
}

int buttonWidth(const char *name) {
    if (isSymbol(name))
        return kIcon;
    if (const char *slash = strchr(name, '/'))
        return buttonWidth(std::string(name, slash).c_str()) + 6 + buttonWidth(slash + 1);
    return Canvas::width(name, kFontStrong) + 24;
}

int button(Canvas &c, int x, int y, const char *name) {
    if (isSymbol(name)) {
        c.round(x, y, kIcon, kIcon, kIcon / 2, kChip);
        return c.text(x, y, name, kFontIcons, symbolColor(name[0]), kChip);
    }
    if (const char *slash = strchr(name, '/'))
        return button(c, button(c, x, y, std::string(name, slash).c_str()) + 6, y, slash + 1);
    const int w = buttonWidth(name);
    c.round(x, y, w, kIcon, 10, kChip);
    c.text(x + 12, y + 2, name, kFontStrong, kText, kChip);
    return x + w;
}

int hint(Canvas &c, int x, int y, const char *name, const std::string &action) {
    return c.text(button(c, x, y, name) + 12, y + 2, action, kFontSmall, kDim, kBg) + 44;
}

int hintToggle(Canvas &c, int x, int y, const char *name, const char *what, const std::string &value,
               Color color) {
    const int end = c.text(button(c, x, y, name) + 12, y + 2, what, kFontSmall, kDim, kBg);
    return c.text(end + 12, y + 2, value, kFontStrong, color, kBg) + 44;
}

namespace {

void header(Canvas &c, const suite::State &s) {
    static const char *const kNames[suite::kTabs] = {"Temperatura", "60 FPS", "Estado", "Limpieza", "Disco", "Mando", "Sistema"};
    c.text(c.text(kLeft, 42, "PS4 Suite", kFontTitle, kText, kBg) + 18, 63, "1.04", kFontSmall, kFaint, kBg);

    const int t = s.thermal.temperature;
    const std::string value = t >= 0 ? std::to_string(t) + " °C" : "-- °C";
    const int w = 118 + Canvas::width(value, kFontMedium), x = kLeft + kWidth - w;
    c.round(x, 44, w, 60, 30, kPanel);
    c.text(x + 26, 57, "CPU", kFontSmall, kDim, kPanel);
    c.text(x + 92, 52, value, kFontMedium, t >= 0 ? temperatureColor(t) : kDim, kPanel);

    if (s.alerting) {
        const std::string text = "Temperatura alta: pasó tu alerta de " +
                                 std::to_string(s.tools.settings.alert) + " °C";
        const int aw = Canvas::width(text, kFontStrong) + 60, ax = x - 20 - aw;
        c.round(ax, 44, aw, 60, 30, kRed);
        c.text(ax + 30, 57, text, kFontStrong, kBg, kRed);
    }

    constexpr int kY = 134, kH = 72;
    c.round(kLeft, kY, kWidth, kH, kH / 2, kPanel);
    button(c, kLeft + 24, kY + 17, "L1");
    button(c, kLeft + kWidth - 24 - buttonWidth("R1"), kY + 17, "R1");
    // Cada pestaña mide lo que su nombre, con el mismo margen para todas.
    int names = 0;
    for (const char *name : kNames)
        names += Canvas::width(name, kFontMedium);
    const int margin = (kWidth - 200 - names) / suite::kTabs;
    int tx = kLeft + 100;
    for (int i = 0; i < suite::kTabs; i++) {
        const bool on = i == s.tab;
        const int tabW = Canvas::width(kNames[i], kFontMedium) + margin;
        if (on)
            c.round(tx, kY + 8, tabW, kH - 16, (kH - 16) / 2, kAccent);
        textCenter(c, tx, tabW, kY + 14, kNames[i], kFontMedium, on ? kBg : kDim, on ? kAccent : kPanel);
        tx += tabW;
    }
}

void statsPanel(Canvas &c, const suite::Stats &s) {
    constexpr int kW = 560, kX = kLeft + kWidth - kW, kY = 236;
    const auto ms = [](double v) { return monitor::formatDecimal(v, v < 100 ? 1 : 0) + " ms"; };
    const std::pair<const char *, std::string> rows[] = {
        {"Abrir la app", ms(s.startMs)},
        {"Dibujar la pantalla", ms(s.drawMs)},
        {"Enviarla a la TV", ms(s.presentMs)},
        {"Pantalla más lenta", ms(s.worstMs)},
        {"Pantallas dibujadas", std::to_string(s.frames)},
        {"Buscar juegos", s.scanMs > 0 ? ms(s.scanMs) : "Sin medir"},
        {"Memoria en uso (aprox.)", s.appMemory ? monitor::formatBytes(s.appMemory) : "Sin lectura"},
    };
    c.round(kX - 3, kY - 3, kW + 6, 446, kRadius + 3, kAccent);
    card(c, kX, kY, kW, 440, kBg);
    c.text(kX + 30, kY + 20, "Rendimiento de la app", kFontMedium, kText, kBg);
    int y = kY + 84;
    for (const auto &r : rows) {
        c.text(kX + 30, y, r.first, kFontSmall, kDim, kBg);
        textRight(c, kX + kW - 30, y, r.second, kFontStrong, kText, kBg);
        y += 42;
    }
    c.text(button(c, kX + 30, y + 8, "L3") + 12, y + 10, "Ocultar", kFontSmall, kDim, kBg);
}

} // namespace

void drawScreen(Canvas &c, const suite::State &s) {
    c.clear(kBg);
    header(c, s);
    if (s.tab == suite::Temperature)
        drawThermal(c, s.thermal);
    else if (s.tab == suite::Fps)
        drawFps(c, s.fps);
    else if (s.tab == suite::Disk)
        drawDisk(c, s.perf, s.space);
    else if (s.tab == suite::Pad)
        drawPad(c, s.pad);
    else if (s.tab == suite::System)
        drawTools(c, s.tools);
    else
        drawPerf(c, s.perf);
    const char *exit = s.tab == suite::Fps && s.fps.inPatches ? "Volver" : "Salir";
    if (!s.pad.active())
        hint(c, kLeft + kWidth - Canvas::width(exit, kFontSmall) - 12 - kIcon, kHintY, "O", exit);
    if (s.stats.visible)
        statsPanel(c, s.stats);
}

void drawBusy(Canvas &c, const std::string &text, int percent, const char *note) {
    constexpr int kX = 510, kY = 410, kW = 900, kH = 250;
    c.dim();
    card(c, kX, kY, kW, kH);
    textCenter(c, kX, kW, kY + (percent >= 0 ? 44 : 100), text, kFontMedium, kText, kPanel);
    if (percent < 0)
        return;
    bar(c, kX + 60, kY + 118, kW - 120, 20, static_cast<uint64_t>(percent), 100, kAccent);
    textCenter(c, kX, kW, kY + 170, note, kFontSmall, kDim, kPanel);
}
