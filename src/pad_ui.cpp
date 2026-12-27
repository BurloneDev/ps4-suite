#include <math.h>
#include <algorithm>
#include "ui.h"
#include "ui_common.h"

using padtest::Centre;

namespace {

constexpr int kH = kBottom - kTop;
constexpr int kX1 = kLeft, kW1 = 600, kX2 = kX1 + kW1 + 20, kW2 = 640, kX3 = kX2 + kW2 + 20,
              kW3 = kLeft + kWidth - kX3;

void buttons(Canvas &c, const padtest::State &s) {
    card(c, kX1, kTop, kW1, kH);
    c.text(kX1 + 30, kTop + 22, "Botones", kFontMedium, kText, kPanel);
    textRight(c, kX1 + kW1 - 30, kTop + 29, std::to_string(padtest::testedCount(s)) + " de " +
              std::to_string(padtest::kButtons), kFontStrong, kDim, kPanel);
    constexpr int kGap = 14, kCell = (kW1 - 60 - 3 * kGap) / 4, kCellH = 112;
    for (int i = 0; i < padtest::kButtons; i++) {
        const padtest::ButtonInfo &b = padtest::kList[i];
        const int x = kX1 + 30 + i % 4 * (kCell + kGap), y = kTop + 88 + i / 4 * (kCellH + kGap);
        const bool down = s.pad.buttons & b.bit, bad = s.stuck & b.bit && s.phase != padtest::Phase::Resting;
        const Color bg = bad ? kRed : down ? kAccent : kChip;
        const Color fg = bad || down ? kBg : s.tested & b.bit ? kGreen : kDim;
        c.round(x, y, kCell, kCellH, 14, bg);
        const Font &f = b.label[1] ? kFontStrong : kFontIcons;
        textCenter(c, x, kCell, y + 26, b.label, f, fg, bg);
        c.round(x + kCell / 2 - 18, y + kCellH - 24, 36, 6, 3, s.tested & b.bit ? (down ? kBg : kGreen) : kTrack);
    }
    c.text(kX1 + 30, kBottom - 46, "Share y PS no se pueden probar.", kFontSmall, kFaint, kPanel);
}

void stick(Canvas &c, const padtest::Stick &s, int x, int w, const char *name) {
    constexpr int kR = 112;
    const int cx = x + w / 2, cy = kTop + 246;
    textCenter(c, x, w, kTop + 80, name, kFontSmall, kDim, kPanel);
    c.round(cx - kR, cy - kR, 2 * kR, 2 * kR, kR, kTrack);
    c.round(cx - kR + 3, cy - kR + 3, 2 * kR - 6, 2 * kR - 6, kR - 3, kBg);
    for (int i = 0; i < padtest::kSectors; i++) {
        const double a = i * 2 * M_PI / padtest::kSectors;
        const int px = cx + static_cast<int>(lround(cos(a) * (kR + 14))), py = cy + static_cast<int>(lround(sin(a) * (kR + 14)));
        c.round(px - 5, py - 5, 10, 10, 5, s.sectors >> i & 1 ? kGreen : kTrack);
    }
    c.rect(cx - 12, cy, 25, 1, kFaint);
    c.rect(cx, cy - 12, 1, 25, kFaint);
    const double d = std::max(1.0, hypot(s.x, s.y) / 127); // las esquinas no salen del circulo
    const int px = cx + static_cast<int>(s.x / d * (kR - 22) / 127), py = cy + static_cast<int>(s.y / d * (kR - 22) / 127);
    c.round(px - 16, py - 16, 32, 32, 16, kAccent);

    const auto line = [&](int y, const char *what, const std::string &value, Color color) {
        c.text(x + 14, y, what, kFontSmall, kDim, kPanel);
        textRight(c, x + w - 14, y, value, kFontStrong, color, kPanel);
    };
    const auto signedText = [](int v) { return (v > 0 ? "+" : "") + std::to_string(v); };
    line(kTop + 400, "Posición", signedText(s.x) + " / " + signedText(s.y), kText);
    const Centre state = s.centre();
    line(kTop + 446, "Desvío", state == Centre::Unknown ? "--" : std::to_string(s.rest * 100 / 128) + " %",
         state == Centre::Good ? kGreen : state == Centre::Slight ? kYellow : state == Centre::Bad ? kRed : kDim);
    line(kTop + 492, "Borde", std::to_string(s.reached()) + " de " + std::to_string(padtest::kSectors),
         s.reached() == padtest::kSectors ? kGreen : kText);
}

void sticks(Canvas &c, const padtest::State &s) {
    card(c, kX2, kTop, kW2, kH);
    c.text(kX2 + 30, kTop + 22, "Sticks", kFontMedium, kText, kPanel);
    constexpr int kHalf = (kW2 - 40) / 2;
    stick(c, s.left, kX2 + 20, kHalf, "Izquierdo");
    stick(c, s.right, kX2 + 20 + kHalf, kHalf, "Derecho");
    c.text(kX2 + 34, kBottom - 46, "Hasta 9 % de desvío se da por bueno.", kFontSmall, kFaint, kPanel);
}

void trigger(Canvas &c, int y, const char *name, int value, int best, const char *motor) {
    const int x = kX3 + 30, w = kW3 - 60;
    c.text(x, y, name, kFontStrong, kText, kPanel);
    c.text(x + 52, y, motor, kFontSmall, kDim, kPanel);
    textRight(c, x + w, y, "Máx. " + std::to_string(best * 100 / 255) + " %", kFontStrong, best >= 250 ? kGreen : kDim, kPanel);
    bar(c, x, y + 42, w, 16, value, 255, kAccent);
}

void rest(Canvas &c, const padtest::State &s) {
    card(c, kX3, kTop, kW3, kH);
    c.text(kX3 + 30, kTop + 22, "Gatillos y panel", kFontMedium, kText, kPanel);
    trigger(c, kTop + 84, "L2", s.pad.l2, s.maxL2, "vibra fuerte");
    trigger(c, kTop + 166, "R2", s.pad.r2, s.maxR2, "vibra suave");
    const int x = kX3 + 30, w = kW3 - 60, y = kTop + 300, h = w * input::Pad::kTouchH / input::Pad::kTouchW;
    c.text(x, y - 44, "Panel táctil", kFontSmall, kDim, kPanel);
    textRight(c, x + w, y - 44, s.maxFingers ? std::to_string(s.maxFingers) + (s.maxFingers == 1 ? " dedo" : " dedos") : "--",
              kFontStrong, s.maxFingers ? kGreen : kDim, kPanel);
    c.round(x, y, w, h, 14, kTrack);
    c.round(x + 3, y + 3, w - 6, h - 6, 12, s.pad.buttons & input::TouchPad ? kSelected : kBg);
    for (int i = 0; i < s.pad.fingers; i++) {
        const int px = x + 20 + std::min<int>(s.pad.touch[i].x, input::Pad::kTouchW) * (w - 40) / input::Pad::kTouchW;
        const int py = y + 20 + std::min<int>(s.pad.touch[i].y, input::Pad::kTouchH) * (h - 40) / input::Pad::kTouchH;
        c.round(px - 14, py - 14, 28, 28, 14, i ? kGreen : kAccent);
    }
    c.textWrap(x, y + h + 18, w, 2, "Triángulo, Círculo, X y Cuadrado cambian la luz del mando.", kFontSmall, kFaint, kPanel);
}

} // namespace

void drawPad(Canvas &c, const padtest::State &s) {
    buttons(c, s);
    sticks(c, s);
    rest(c, s);
    perf::Tone tone;
    const std::string text = padtest::message(s, &tone);
    messageBar(c, text, toneColor(tone));
    if (s.active())
        hint(c, hint(c, kLeft, kHintY, "O", "o") - 30, kHintY, "OPTIONS", "Mantener 2 segundos para terminar");
    else
        hint(c, kLeft, kHintY, "X", s.done ? "Probar de nuevo" : "Empezar la prueba");
}
