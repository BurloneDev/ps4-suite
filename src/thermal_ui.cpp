#include "ui.h"
#include "ui_common.h"

#include <algorithm>
#include <cmath>

namespace {
constexpr int kCardW = 870, kCardH = 410, kRight = kLeft + kWidth - kCardW, kBarY = kTop + 306;

void bigValue(Canvas &c, int x, int value, Color color) {
    const int end = c.text(x, kTop + 54, value >= 0 ? std::to_string(value) : "--", kFontHuge, color, kPanel);
    c.text(end + 16, kTop + 96, "°C", kFontTitle, color, kPanel);
}

// Escala horizontal en grados, para la temperatura y para el umbral.
struct Scale {
    int x, w, min, max;
    int at(int t) const { return x + (std::max(min, std::min(max, t)) - min) * w / (max - min); }
    void label(Canvas &c, int t, Color color) const {
        const std::string s = std::to_string(t) + "°";
        c.text(at(t) - Canvas::width(s, kFontSmall) / 2, kBarY + 38, s, kFontSmall, color, kPanel);
    }
};

// Ultimos diez minutos. La escala es fija para que la altura signifique siempre
// lo mismo.
void historyChart(Canvas &c, const thermal::State &s, int x, int y, int w, int h) {
    constexpr int kMin = 40, kMax = 95, kCount = thermal::History::kSize;
    const auto at = [&](float t) {
        return y + h - (std::max(float(kMin), std::min(float(kMax), t)) - kMin) * h / (kMax - kMin);
    };
    for (const int t : {50, 70, 90}) {
        const int line = static_cast<int>(at(t));
        c.rect(x, line, w, 1, kTrack);
        textRight(c, x - 14, line - 17, std::to_string(t), kFontSmall, kFaint, kPanel);
    }
    if (s.applied >= 0) // umbral, en trazos
        for (int dash = x; dash < x + w; dash += 18)
            c.rect(dash, static_cast<int>(at(s.applied)) - 1, std::min(10, x + w - dash), 2, kDim);
    const uint8_t *v = s.history.values;
    for (int px = 0; px < w; px++) {
        const float place = float(px) * (kCount - 1) / (w - 1);
        const int i = std::min(kCount - 2, static_cast<int>(place));
        if (!v[i] || !v[i + 1])
            continue;
        const float part = place - i, here = at(v[i] + (v[i + 1] - v[i]) * part);
        const float slope = std::abs(at(v[i + 1]) - at(v[i])) * (kCount - 1) / (w - 1) / 2;
        c.column(x + px, here - 1.5f - slope, here + 1.5f + slope, kAccent);
    }
    if (v[kCount - 1]) {
        const int dot = static_cast<int>(at(v[kCount - 1]));
        c.round(x + w - 8, dot - 8, 16, 16, 8, kPanel);
        c.round(x + w - 6, dot - 6, 12, 12, 6, kAccent);
    }
    c.text(x, y + h + 10, "Hace 10 min", kFontSmall, kFaint, kPanel);
    textRight(c, x + w, y + h + 10, "Ahora", kFontSmall, kFaint, kPanel);
}

void temperaturePanel(Canvas &c, const thermal::State &s) {
    const int x = kLeft + 40, t = s.temperature;
    card(c, kLeft, kTop, kCardW, kCardH);
    c.text(x, kTop + 24, "Temperatura de la CPU", kFontSmall, kDim, kPanel);
    bigValue(c, x, t, t >= 0 ? temperatureColor(t) : kDim);
    int low = 0, high = 0;
    if (s.history.range(&low, &high)) {
        const std::string span = "Mín. " + std::to_string(low) + "°   Máx. " + std::to_string(high) + "°";
        c.text(x, kBarY - 8, span, kFontStrong, kText, kPanel);
    }
    if (s.applied >= 0) {
        for (int i = 0; i < 2; i++) // la misma marca que en el grafico
            c.rect(x + i * 18, kBarY + 53, 10, 2, kDim);
        c.text(x + 40, kBarY + 36, "Umbral " + std::to_string(s.applied) + "°", kFontSmall, kDim, kPanel);
    }
    historyChart(c, s, kLeft + 470, kTop + 76, kCardW - 510, 256);
}

void targetPanel(Canvas &c, const thermal::State &s) {
    const int x = kRight + 40;
    card(c, kRight, kTop, kCardW, kCardH);
    c.text(x, kTop + 24, "Umbral del ventilador", kFontSmall, kDim, kPanel);
    const bool pending = s.selected != s.applied;
    if (s.applied < 0)
        badge(c, kRight + kCardW - 30, kTop + 22, "Sin lectura", kRed);
    else
        badge(c, kRight + kCardW - 30, kTop + 22, pending ? "Sin aplicar" : "Aplicado", pending ? kYellow : kGreen);
    bigValue(c, x, s.selected, pending ? kAccent : kText);

    const Scale scale = {x + 11, kCardW - 102, fan::kMinTarget, fan::kMaxTarget};
    c.round(x, kBarY, kCardW - 80, 22, 11, kTrack);
    for (const thermal::Profile &p : thermal::kProfiles) {
        c.round(scale.at(p.target) - 5, kBarY + 6, 10, 10, 5, kFaint);
        scale.label(c, p.target, p.target == s.selected ? kText : kDim);
    }
    if (s.applied >= fan::kMinTarget && s.applied <= fan::kMaxTarget)
        c.round(scale.at(s.applied) - 11, kBarY, 22, 22, 11, kDim);
    const int knob = scale.at(s.selected);
    c.round(knob - 18, kBarY - 7, 36, 36, 18, pending ? kAccent : kText);
}

void profileCards(Canvas &c, const thermal::State &s) {
    constexpr int kGap = 20, kW = (kWidth - 3 * kGap) / 4, kY = kTop + kCardH + 20, kH = kBottom - kY;
    for (int i = 0; i < thermal::kProfileCount; i++) {
        const thermal::Profile &p = thermal::kProfiles[i];
        const int x = kLeft + i * (kW + kGap);
        const bool selected = p.target == s.selected;
        const Color bg = selected ? kSelected : kPanel;
        if (selected)
            c.round(x - 3, kY - 3, kW + 6, kH + 6, kRadius + 3, kAccent);
        card(c, x, kY, kW, kH, bg);
        c.text(x + 30, kY + 28, std::string(p.key) + " · " + p.name, kFontSmall, selected ? kText : kDim, bg);
        c.text(x + 30, kY + 78, std::to_string(p.target) + " °C", kFontTitle, kText, bg);
        if (p.target == s.applied) {
            const int w = Canvas::width("Activo", kFontStrong);
            c.round(x + kW - 30 - w - 24, kY + 101, 12, 12, 6, kGreen);
            c.text(x + kW - 30 - w, kY + 90, "Activo", kFontStrong, kGreen, bg);
        }
    }
}
} // namespace

void drawThermal(Canvas &c, const thermal::State &s) {
    temperaturePanel(c, s);
    targetPanel(c, s);
    profileCards(c, s);
    messageBar(c, s.message, s.messageKind == thermal::MessageKind::Good ? kGreen
                           : s.messageKind == thermal::MessageKind::Bad ? kRed : kText);
    int x = hint(c, kLeft, kHintY, "L2/R2", "Cambiar perfil");
    x = hint(c, x, kHintY, "D", "±1 °C");
    x = hint(c, x, kHintY, "X", "Aplicar");
    hint(c, x, kHintY, "T", "Restaurar 79 °C");
}
