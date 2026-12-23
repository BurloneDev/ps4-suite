#include "ui.h"
#include "ui_common.h"

#include <algorithm>

namespace {
constexpr int kListW = 1080, kRight = kLeft + kListW + 20, kRightW = kWidth - kListW - 20;

std::string partsOf(const storage::Usage &u) {
    using monitor::formatBytes;
    std::string s;
    const auto add = [&s](const char *name, uint64_t bytes) {
        if (bytes)
            s += (s.empty() ? "" : " · ") + std::string(name) + " " + formatBytes(bytes);
    };
    add("Base", u.app);
    add("Actualización", u.patch);
    add("Extras", u.extra);
    return s;
}

void usageList(Canvas &c, const storage::State &s) {
    constexpr int kRowH = 92, kRows = 6, kFirstY = kTop + 72;
    const int count = static_cast<int>(s.items.size());
    card(c, kLeft, kTop, kListW, kBottom - kTop);
    c.text(kLeft + 36, kTop + 20, "Espacio por juego", kFontSmall, kDim, kPanel);
    if (!count) {
        c.text(kLeft + 36, kFirstY + 10, s.loaded ? "Sin juegos detectados" : "Sin calcular", kFontMedium, kDim, kPanel);
        return;
    }
    textRight(c, kLeft + kListW - 40, kTop + 20,
              std::to_string(count) + (count == 1 ? " título · " : " títulos · ") + monitor::formatBytes(s.total),
              kFontStrong, kText, kPanel);
    const int first = firstRow(s.row, count, kRows);
    for (int i = first; i < std::min(count, first + kRows); i++) {
        const storage::Usage &u = s.items[i];
        const int y = kFirstY + (i - first) * kRowH;
        const bool selected = i == s.row;
        const Color bg = selected ? kSelected : kPanel;
        if (selected)
            row(c, kLeft + 8, y, kListW - 32, kRowH - 4, bg, true);
        const std::string size = monitor::formatBytes(u.total());
        const int right = kLeft + kListW - 40;
        textRight(c, right, y + 3, size, kFontMedium, kText, bg);
        c.textFit(kLeft + 36, y + 3, right - Canvas::width(size, kFontMedium) - kLeft - 66, u.title, kFontMedium, kText, bg);
        if (selected)
            c.textFit(kLeft + 36, y + 46, kListW - 80, partsOf(u), kFontSmall, kDim, bg);
        else // comparado con el mas grande
            bar(c, kLeft + 36, y + 60, kListW - 76, 10, u.total(), s.items[0].total(), kAccent);
    }
    scrollBar(c, kLeft + kListW - 16, kFirstY, kRowH * kRows, first, kRows, count);
}

void metric(Canvas &c, int i, const char *name, const std::string &value, const char *unit) {
    const int y = kTop + 72 + i * 72;
    c.text(kRight + 36, y + 8, name, kFontSmall, kDim, kPanel);
    const int x = kRight + kRightW - 110;
    c.text(x + 12, y + 8, unit, kFontSmall, kDim, kPanel);
    textRight(c, x, y - 8, value, kFontTitle, kText, kPanel);
}

void benchPanel(Canvas &c, const perf::State &s) {
    using monitor::formatDecimal;
    const bench::Result &r = s.bench;
    const bool done = s.benchDone;
    card(c, kRight, kTop, kRightW, kBottom - kTop);
    c.text(kRight + 36, kTop + 20, "Velocidad del disco", kFontSmall, kDim, kPanel);
    metric(c, 0, "Escritura", done ? formatDecimal(r.writeMBs, 0) : "-", "MB/s");
    metric(c, 1, "Lectura", done ? formatDecimal(r.readMBs, 0) : "-", "MB/s");
    metric(c, 2, "Acceso", done ? formatDecimal(r.accessMs, r.accessMs < 1 ? 2 : 1) : "-", "ms");
    const int y = kTop + 304;
    c.rect(kRight + 36, y, kRightW - 72, 2, kChip);
    if (!done) {
        c.textWrap(kRight + 36, y + 24, kRightW - 72, 8,
                   "Pulsa X para medir. Crea un archivo temporal de 256 MB en /user, lo lee y lo borra. "
                   "Con un disco normal tarda unos 10 segundos. Pausa las descargas antes de empezar.",
                   kFontSmall, kDim, kPanel);
        return;
    }
    const bench::Diagnosis d = bench::diagnose(r);
    const Color color = d.level == bench::Level::Good ? kGreen
                      : d.level == bench::Level::Normal ? kAccent : kYellow;
    c.text(kRight + 36, y + 24, d.title, kFontMedium, color, kPanel);
    c.textWrap(kRight + 36, y + 82, kRightW - 72, 7, d.detail, kFontSmall, kText, kPanel);
}
} // namespace

void drawDisk(Canvas &c, const perf::State &s, const storage::State &space) {
    usageList(c, space);
    benchPanel(c, s);
    messageBar(c, s.message, toneColor(s.tone));
    int x = hint(c, kLeft, kHintY, "D", "Ver detalle");
    x = hint(c, x, kHintY, "X", "Medir el disco");
    hint(c, x, kHintY, "T", "Calcular de nuevo");
}
