// Lo especifico de la consola: ventana SDL2, mando, permisos y salida.
#pragma once
#include <stdint.h>
#include "canvas.h"
#include "fan_control.h"
#include "input.h"
#include "pad_test.h"

namespace platform {
bool initVideo();
Canvas canvas();
void present();
bool initPad();
input::Pad readPad();
void setPadOutput(const padtest::Output &o); // vibracion y luz
int requestPrivileges();   // 0 = GoldHEN los concedio
const fan::Backend &fanBackend();
void sleepFrame();
[[noreturn]] void exitApp();
} // namespace platform
