// Botones del mando, sin nada de la consola: se prueba en PC.
#pragma once
#include <stdint.h>

namespace input {

enum Button : uint32_t {
    Up = 1, Down = 2, Left = 4, Right = 8, L1 = 16, R1 = 32, L2 = 64, R2 = 128,
    Cross = 256, Circle = 512, Square = 1024, Triangle = 2048, Options = 4096, L3 = 8192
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
