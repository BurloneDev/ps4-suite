#include "pad_test.h"

#include <math.h>
#include <algorithm>

namespace padtest {
namespace {

constexpr int kEdge = 110;             // distancia que cuenta como borde
constexpr int kGoodRest = 12, kSlightRest = 25;
constexpr int kFullTrigger = 250;

int distance(const Stick &s) { return static_cast<int>(lround(hypot(s.x, s.y))); }

void read(Stick &s, uint8_t x, uint8_t y) {
    s.x = x - 128;
    s.y = y - 128;
}

void markEdge(Stick &s) {
    if (distance(s) < kEdge)
        return;
    const double turn = atan2(s.y, s.x) / (2 * M_PI) + 1; // 0,5 a 1,5 vueltas
    s.sectors |= 1u << (static_cast<int>(lround(turn * kSectors)) % kSectors);
}

// Los gatillos hacen vibrar cada motor y los simbolos cambian la luz.
Output respond(const input::Pad &p) {
    Output o;
    o.strong = p.l2;
    o.weak = p.r2;
    static const struct { uint32_t bit; uint8_t r, g, b; } kLights[] = {
        {input::Triangle, 0, 255, 70}, {input::Circle, 255, 0, 0},
        {input::Cross, 0, 60, 255},    {input::Square, 255, 0, 140}};
    for (const auto &l : kLights)
        if (p.buttons & l.bit) {
            o.light = true;
            o.r = l.r, o.g = l.g, o.b = l.b;
        }
    return o;
}

std::string names(uint32_t mask) {
    std::string out;
    for (const ButtonInfo &b : kList)
        if (mask & b.bit)
            out += (out.empty() ? "" : ", ") + std::string(b.name);
    return out;
}

uint32_t allButtons() {
    uint32_t all = 0;
    for (const ButtonInfo &b : kList)
        all |= b.bit;
    return all;
}

bool same(const input::Pad &a, const input::Pad &b) {
    if (a.connected != b.connected || a.buttons != b.buttons || a.lx != b.lx || a.ly != b.ly ||
        a.rx != b.rx || a.ry != b.ry || a.l2 != b.l2 || a.r2 != b.r2 || a.fingers != b.fingers)
        return false;
    for (int i = 0; i < a.fingers; i++)
        if (a.touch[i].x != b.touch[i].x || a.touch[i].y != b.touch[i].y)
            return false;
    return true;
}

void finish(State &s) {
    s.phase = Phase::Idle;
    s.done = true;
    s.pad = input::Pad();
    s.left.x = s.left.y = s.right.x = s.right.y = 0;
    s.output = Output();
}

} // namespace

const ButtonInfo kList[kButtons] = {
    {input::L1, "L1", "L1"},          {input::L2, "L2", "L2"},
    {input::R2, "R2", "R2"},          {input::R1, "R1", "R1"},
    {input::Up, "Arriba", "Arriba"},  {input::Down, "Abajo", "Abajo"},
    {input::Triangle, "T", "Triángulo"}, {input::Circle, "O", "Círculo"},
    {input::Left, "Izq.", "Izquierda"}, {input::Right, "Der.", "Derecha"},
    {input::Square, "S", "Cuadrado"}, {input::Cross, "X", "X"},
    {input::L3, "L3", "L3"},          {input::TouchPad, "Panel", "Panel táctil"},
    {input::Options, "Options", "Options"}, {input::R3, "R3", "R3"},
};

int Stick::reached() const { return __builtin_popcount(sectors); }

Centre Stick::centre() const {
    return rest < 0 ? Centre::Unknown : rest <= kGoodRest ? Centre::Good
         : rest <= kSlightRest ? Centre::Slight : Centre::Bad;
}

bool Output::operator!=(const Output &o) const {
    return strong != o.strong || weak != o.weak || light != o.light || r != o.r || g != o.g || b != o.b;
}

void begin(State &s) {
    s = State();
    s.phase = Phase::Resting;
    s.stuck = allButtons();
}

bool update(State &s, const input::Pad &pad) {
    if (!s.active())
        return false;
    const bool changed = !same(s.pad, pad);
    const uint32_t before = s.pad.buttons;
    s.pad = pad;
    if (!pad.connected) { // nada que medir, y sin ordenes pendientes
        s.output = Output();
        s.holding = 0;
        return changed;
    }
    read(s.left, pad.lx, pad.ly);
    read(s.right, pad.rx, pad.ry);
    if (s.phase == Phase::Resting) {
        // Primer segundo sin tocar nada: desvio de los sticks y botones atascados.
        s.left.rest = std::max(s.left.rest, distance(s.left));
        s.right.rest = std::max(s.right.rest, distance(s.right));
        s.stuck &= pad.buttons;
        if (++s.frames < kRestFrames)
            return changed;
        s.phase = Phase::Running;
        return true;
    }
    s.tested |= pad.buttons & ~s.stuck;
    markEdge(s.left);
    markEdge(s.right);
    s.maxL2 = std::max<int>(s.maxL2, pad.l2);
    s.maxR2 = std::max<int>(s.maxR2, pad.r2);
    s.maxFingers = std::max(s.maxFingers, pad.fingers);
    s.output = respond(pad);
    // Mantener Circulo u Options termina, si se pulso durante la prueba.
    const uint32_t exits = (input::Circle | input::Options) & ~s.stuck;
    const uint32_t held = pad.buttons & exits;
    if (held & ~before)
        s.holding = 1;
    else if (!held)
        s.holding = 0;
    else if (s.holding && ++s.holding >= kHoldFrames) {
        finish(s);
        return true;
    }
    return changed || s.holding == kHoldFrames / 3;
}

int testedCount(const State &s) { return __builtin_popcount(s.tested); }

bool complete(const State &s) {
    return testedCount(s) == kButtons && s.left.reached() == kSectors && s.right.reached() == kSectors &&
           s.maxL2 >= kFullTrigger && s.maxR2 >= kFullTrigger && s.maxFingers > 0;
}

std::string message(const State &s, perf::Tone *tone) {
    using perf::Tone;
    *tone = Tone::Info;
    if (s.active() && !s.pad.connected) {
        *tone = Tone::Bad;
        return "Mando desconectado. Pulsa el botón PS para conectarlo de nuevo.";
    }
    if (s.phase == Phase::Resting)
        return "Suelta el mando un segundo: se mide el centro de los sticks.";
    if (s.phase == Phase::Running && s.holding >= kHoldFrames / 3)
        return "Sigue manteniendo para terminar…";
    if (!s.active() && !s.done)
        return "Pulsa X y deja los sticks quietos un segundo.";
    if (s.stuck) {
        *tone = Tone::Bad;
        return "Parece atascado: " + names(s.stuck) + ".";
    }
    if (s.left.centre() == Centre::Bad || s.right.centre() == Centre::Bad) {
        *tone = Tone::Warning;
        const bool both = s.left.centre() == s.right.centre();
        return std::string(both ? "Los dos sticks no vuelven" : s.left.centre() == Centre::Bad
                               ? "El stick izquierdo no vuelve" : "El stick derecho no vuelve") + " bien al centro.";
    }
    if (complete(s)) {
        *tone = Tone::Good;
        return "Todo responde bien.";
    }
    if (s.phase == Phase::Running)
        return "Pulsa todos los botones, gira los sticks por el borde y aprieta los gatillos a fondo.";
    const uint32_t missing = allButtons() & ~s.tested;
    return missing ? "Prueba terminada. Sin respuesta o sin probar: " + names(missing) + "."
                   : "Prueba terminada. Los 16 botones responden; falta completar sticks, gatillos o panel.";
}

} // namespace padtest
