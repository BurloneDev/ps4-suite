#include "ui.h"
#include "ui_common.h"

#include <algorithm>

namespace {

void resource(Canvas &c, int x, int w, const char *name, bool ok, const std::string &main,
              const std::string &detail, uint64_t used, uint64_t total, Color color) {
    card(c, x, kTop, w, 230);
    c.text(x + 36, kTop + 18, name, kFontSmall, kDim, kPanel);
    if (!ok) {
        c.text(x + 36, kTop + 62, "No disponible", kFontTitle, kDim, kPanel);
        c.textWrap(x + 36, kTop + 136, w - 72, 2, detail, kFontSmall, kDim, kPanel);
        return;
    }
    c.text(x + 36, kTop + 58, main, kFontTitle, color, kPanel);
    if (total)
        bar(c, x + 36, kTop + 136, w - 72, 22, used, total, color);
    c.text(x + 36, kTop + 176, detail, kFontSmall, kDim, kPanel);
}

void check(Canvas &c, int y, bool ok, const std::string &text) {
    const Color color = ok ? kGreen : kYellow;
    c.round(kLeft + 40, y, 110, 42, 21, color);
    const char *label = ok ? "OK" : "OJO";
    c.text(kLeft + 95 - Canvas::width(label, kFontStrong) / 2, y + 4, label, kFontStrong, kBg, color);
    c.textFit(kLeft + 180, y + 5, kWidth - 220, text, kFontSmall, kText, kPanel);
}

void statusTab(Canvas &c, const perf::State &s) {
    using monitor::formatBytes;
    const monitor::Snapshot &m = s.system;
    const bool low = m.lowDisk();
    resource(c, kLeft, 640, low ? "Disco · Queda poco espacio" : "Disco", m.diskOk, formatBytes(m.diskFree) + " libres",
             !m.diskOk ? m.diskError : formatBytes(m.diskUsed) + " usados de " + formatBytes(m.diskTotal),
             m.diskUsed, m.diskTotal, low ? kRed : kGreen);
    resource(c, kLeft + 660, 640, m.memoryIsAppPool ? "RAM para juegos y apps" : "Memoria RAM", m.memoryOk, formatBytes(m.memFree) + " libres",
             !m.memoryOk ? m.memoryError : formatBytes(m.memUsed()) + " en uso de " + formatBytes(m.memTotal), m.memUsed(),
             m.memTotal, kAccent);
    resource(c, kLeft + 1320, 440, "Encendida hace", true, monitor::formatUptime(m.uptimeSeconds),
             "", 0, 0, kText);

    const int y = kTop + 250;
    card(c, kLeft, y, kWidth, kBottom - y);
    const perf::ReadyCheck &r = s.ready;
    if (!r.done) {
        c.text(kLeft + 40, y + 34, "Listo para jugar", kFontTitle, kText, kPanel);
        c.textWrap(kLeft + 40, y + 110, kWidth - 80, 3,
                   "Un toque de X borra los temporales seguros y comprueba que quede espacio libre "
                   "suficiente. No toca partidas guardadas, juegos ni plugins.ini.",
                   kFontMedium, kDim, kPanel);
        c.round(kLeft + 40, y + 256, 400, 78, 39, kAccent);
        c.text(button(c, kLeft + 64, y + 276, "X") + 20, y + 272, "Preparar ahora", kFontMedium, kBg, kAccent);
        return;
    }
    const Color color = r.ok ? kGreen : kYellow;
    accentCard(c, kLeft, y, kWidth, kBottom - y, color);
    c.text(kLeft + 40, y + 34, r.ok ? "Listo para jugar" : "Revisa esto antes de jugar", kFontTitle,
           color, kPanel);
    check(c, y + 120, r.cleaned.failed == 0,
          "Temporales: " + (r.cleaned.files || r.cleaned.failed ? formatBytes(r.cleaned.bytes) + " liberados"
                                                                : std::string("no había nada que borrar")) +
              (r.cleaned.failed ? ", " + std::to_string(r.cleaned.failed) + " sin poder borrar" : ""));
    check(c, y + 184, m.diskOk && !low,
          m.diskOk ? "Espacio libre: " + std::to_string(m.diskFreePercent()) + " % (mínimo recomendado, " +
                         std::to_string(monitor::kMinFreePercent) + " %)"
                   : "Espacio libre: no se pudo leer");
    c.text(kLeft + 40, y + 272, "Cierra otros juegos y pausa las descargas antes de empezar.", kFontSmall, kDim, kPanel);
}

void cleaningTab(Canvas &c, const perf::State &s) {
    static const struct { const char *name, *what; } kRows[] = {
        {"Volcados de fallos", "Informes de juegos y apps que se cerraron, en /data"},
        {"Caché del navegador", "Carpetas de caché de webkit. Conserva appcache y sesiones"},
        {"Logs de GoldHEN", "Solo archivos .log en /data/GoldHEN. No toca plugins.ini"},
    };
    constexpr int kRowH = 134;
    for (int i = 0; i < cleaner::kCategories; i++) {
        const int y = kTop + i * (kRowH + 12);
        const bool here = i == s.row, on = s.selected[i];
        const cleaner::Group &g = s.scan.groups[i];
        const Color bg = here ? kSelected : kPanel;
        card(c, kLeft, y, kWidth, kRowH, bg);
        if (here)
            c.round(kLeft + 14, y + 34, 6, kRowH - 68, 3, kAccent);
        c.round(kLeft + 44, y + 42, 50, 50, 14, on ? kAccent : kFaint);
        c.round(kLeft + 48, y + 46, 42, 42, 10, bg);
        if (on)
            c.round(kLeft + 56, y + 54, 26, 26, 6, kAccent);
        c.text(kLeft + 130, y + 24, kRows[i].name, kFontMedium, kText, bg);
        c.text(kLeft + 130, y + 76, kRows[i].what, kFontSmall, kDim, bg);
        const int right = kLeft + kWidth - 40;
        if (!s.scanned) {
            textRight(c, right, y + 48, "Sin escanear", kFontMedium, kDim, bg);
            continue;
        }
        textRight(c, right, y + 24, monitor::formatBytes(g.bytes), kFontMedium,
                  g.files ? kYellow : kDim, bg);
        std::string count = std::to_string(g.files) + (g.files == 1 ? " archivo" : " archivos");
        if (g.recent)
            count += " · " + std::to_string(g.recent) + (g.recent == 1 ? " reciente se conserva" : " recientes se conservan");
        textRight(c, right, y + 76, count, kFontSmall, kDim, bg);
    }
    const int y = kTop + 3 * (kRowH + 12);
    card(c, kLeft, y, kWidth, kBottom - y);
    if (s.scanned)
        c.text(c.text(kLeft + 40, y + 34, monitor::formatBytes(s.selectedBytes()), kFontTitle, kText, kPanel) + 20,
               y + 46, "se pueden liberar", kFontMedium, kDim, kPanel);
    else
        c.text(kLeft + 40, y + 34, "Pulsa X para escanear", kFontTitle, kText, kPanel);
    c.text(kLeft + 40, y + 114, "Los volcados y logs de las últimas 24 horas se conservan, por si los necesitas.",
           kFontSmall, kDim, kPanel);
}

} // namespace

void drawPerf(Canvas &c, const perf::State &s) {
    if (s.tab == perf::Status)
        statusTab(c, s);
    else
        cleaningTab(c, s);
    messageBar(c, s.message, toneColor(s.tone));
    int x = kLeft;
    if (s.tab == perf::Cleaning) {
        x = hint(c, x, kHintY, "D", "Elegir");
        x = hint(c, x, kHintY, "S", "Marcar o desmarcar");
        hint(c, x, kHintY, "X", s.scanned && !s.scan.items.empty() ? "Limpiar lo marcado" : "Escanear");
    } else {
        hint(c, x, kHintY, "X", "Listo para jugar");
    }
}
