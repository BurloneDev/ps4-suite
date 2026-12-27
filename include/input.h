// Botones del mando, sin nada de la consola: se prueba en PC.
#pragma once
#include <stdint.h>

namespace input {

enum Button : uint32_t {
    Up = 1, Down = 2, Left = 4, Right = 8, L1 = 16, R1 = 32, L2 = 64, R2 = 128,
    Cross = 256, Circle = 512, Square = 1024, Triangle = 2048, Options = 4096, L3 = 8192,
    R3 = 16384, TouchPad = 32768
};

// Lectura completa del mando. Los sticks van de 0 a 255, con el centro en 128.
struct Pad {
    static constexpr int kTouchW = 1920, kTouchH = 942;
    bool connected = false;
    uint32_t buttons = 0;
    uint8_t lx = 128, ly = 128, rx = 128, ry = 128, l2 = 0, r2 = 0;
    int fingers = 0;
    struct { uint16_t x, y; } touch[2] = {};
};

// Convierte botones mantenidos en acciones: una al pulsar y, en Arriba y
// Abajo, repeticion si se mantienen.
class Input {
public:
    uint32_t update(uint32_t held);
private:
    uint32_t previous_ = ~0u; // ignora lo ya pulsado al abrir la app
    int heldFrames_ = 0;
};

} // namespace input
