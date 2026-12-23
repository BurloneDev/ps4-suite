// Pestaña Temperatura: estado y reglas, sin nada de la consola: se prueba en PC.
#pragma once
#include <stdint.h>
#include "fan_control.h"
#include "input.h"

namespace thermal {

struct Profile { const char *key, *name; int target; };
constexpr int kProfileCount = 4;
constexpr Profile kProfiles[kProfileCount] = {
    {"P1", "Frío", 65}, {"P2", "Equilibrado", 70}, {"P3", "Silencioso", 75}, {"P4", "Fábrica", 79}};
constexpr int kFactoryTarget = 79;

int profileFor(int target);             // indice, o -1 si es un valor manual

// Ultimos diez minutos, un punto cada dos segundos. 0 = sin lectura.
struct History {
    static constexpr int kSize = 300, kStepSeconds = 2;
    uint8_t values[kSize] = {}; // del mas viejo al mas nuevo
    int64_t slot = -1;

    bool add(uint64_t seconds, int celsius); // true = punto nuevo
    bool range(int *low, int *high) const;   // false si aun no hay lecturas
};

enum class MessageKind { Info, Good, Bad };

struct State {
    fan::Result device = fan::Result::NotOpen;
    int temperature = -1;               // -1 = sin lectura
    int applied = -1;                   // umbral leido del controlador
    int selected = kFactoryTarget;      // siempre entre 60 y 79
    History history;
    char message[128] = "";
    MessageKind messageKind = MessageKind::Info;
};

void start(State &s, fan::Controller &fc);
bool refresh(State &s, fan::Controller &fc);              // true = cambio algo
void handle(State &s, fan::Controller &fc, uint32_t actions);

// Aplica un umbral y deja el resultado en message, con format como texto.
bool applyTarget(State &s, fan::Controller &fc, int target, const char *format);

} // namespace thermal
