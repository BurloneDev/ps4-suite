// Lo especifico de la consola: ventana SDL2, mando, permisos y salida.
#pragma once
#include <stdint.h>
#include "canvas.h"
#include "fan_control.h"

namespace platform {
bool initVideo();
Canvas canvas();
void present();
bool initPad();
uint32_t heldButtons();    // combinacion de input::Button
int requestPrivileges();   // 0 = GoldHEN los concedio
const fan::Backend &fanBackend();
void sleepFrame();
[[noreturn]] void exitApp();
} // namespace platform
