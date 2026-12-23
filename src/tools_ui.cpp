#include "ui.h"
#include "ui_common.h"

namespace {
constexpr int kCardW = 660, kList = kLeft + kCardW + 20, kListW = kWidth - kCardW - 20;

void fact(Canvas &c, int i, const std::string &name, const std::string &value, bool known = true) {
    const int y = kTop + 84 + i * 88;
    c.text(kLeft + 36, y, name, kFontSmall, kDim, kPanel);
    c.textFit(kLeft + 36, y + 32, kCardW - 72, value, kFontMedium, known ? kText : kDim, kPanel);
}

void systemCard(Canvas &c, const tools::Info &info) {
    card(c, kLeft, kTop, kCardW, kBottom - kTop);
    c.text(kLeft + 36, kTop + 20, "Tu consola", kFontSmall, kDim, kPanel);
    c.rect(kLeft + 36, kTop + 64, kCardW - 72, 2, kChip);
    fact(c, 0, "Modelo", info.model);
    fact(c, 1, "Firmware", info.firmware.empty() ? "Sin lectura" : info.firmware, !info.firmware.empty());
    fact(c, 2, "Dirección IP", info.ip.empty() ? "Sin conexión" : info.ip, !info.ip.empty());
    if (info.usb.empty())
        fact(c, 3, "USB", "No conectado", false);
    for (size_t i = 0; i < info.usb.size(); i++) {
        const tools::Usb &u = info.usb[i];
        fact(c, 3 + static_cast<int>(i), info.usb.size() == 1 ? "USB" : "USB " + std::to_string(i + 1),
             monitor::formatBytes(u.space.available) + " libres de " + monitor::formatBytes(u.space.total));
    }
}

void options(Canvas &c, const tools::State &s) {
    bool hasBackup = false;
    for (const tools::Usb &u : s.info.usb)
        hasBackup = hasBackup || u.hasBackup;
    const int target = s.settings.target, alert = s.settings.alert;
    const struct { const char *name; std::string what, value; Color color; } rows[tools::kRows] = {
        {"Recordar el umbral", target ? "Al abrir la suite aplica " + std::to_string(target) + " °C, el último que usaste"
                                      : "Al abrir la suite aplica el último umbral que uses",
         s.settings.remember ? "Sí" : "No", s.settings.remember ? kGreen : kDim},
        {"Alerta de temperatura", "Avisa en todas las pestañas mientras la suite está abierta",
         alert ? std::to_string(alert) + " °C" : "Apagada", alert ? kGreen : kDim},
        {"Guardar respaldo en USB", "Ajustes, plugins.ini y parches activados", s.info.usb.empty() ? "Sin USB" : "Listo",
         s.info.usb.empty() ? kDim : kGreen},
        {"Restaurar respaldo", "Deja los ajustes y parches como en el respaldo", hasBackup ? "Listo" : "Sin respaldo",
         hasBackup ? kGreen : kDim},
        {"Volver todo a Original", "Ventilador en 79 °C y todos los parches de juegos apagados", "", kDim},
        {"Deshacer", "Vuelve a como estaba antes de restaurar o de pasar a Original", s.canUndo ? "Listo" : "Nada aún",
         s.canUndo ? kGreen : kDim},
    };
    constexpr int kRowH = 103;
    card(c, kList, kTop, kListW, kBottom - kTop);
    for (int i = 0; i < tools::kRows; i++) {
        const int y = kTop + 8 + i * kRowH;
        const bool selected = i == s.row;
        const Color bg = selected ? kSelected : kPanel;
        if (selected)
            row(c, kList + 8, y, kListW - 16, kRowH - 4, bg, true);
        const int right = kList + kListW - 36;
        const int left = rows[i].value.empty() ? right : badge(c, right, y + 30, rows[i].value, rows[i].color);
        c.text(kList + 40, y + 9, rows[i].name, kFontMedium, kText, bg);
        c.textFit(kList + 40, y + 55, left - kList - 60, rows[i].what, kFontSmall, kDim, bg);
    }
}
} // namespace

void drawTools(Canvas &c, const tools::State &s) {
    systemCard(c, s.info);
    options(c, s);
    messageBar(c, s.message, s.tone == tools::Tone::Good ? kGreen : s.tone == tools::Tone::Bad ? kRed : kText);
    const int x = hint(c, kLeft, kHintY, "D", s.row == tools::Alert ? "Elegir y cambiar grados" : "Elegir");
    hint(c, x, kHintY, "X", s.row <= tools::Alert ? "Cambiar" : "Hacerlo ahora");
}
