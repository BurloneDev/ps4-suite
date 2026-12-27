// Pestaña Mando: prueba de botones, sticks, gatillos, panel tactil, vibracion
// y luz. Solo reglas: se prueba en PC.
#pragma once
#include <stdint.h>
#include <string>
#include "input.h"
#include "perf_state.h"

namespace padtest {

constexpr int kButtons = 16;   // Share y PS se los queda el sistema
constexpr int kSectors = 24;   // vuelta del stick por el borde
constexpr int kRestFrames = 60, kHoldFrames = 110; // cuadros a 60 Hz

struct ButtonInfo { uint32_t bit; const char *label, *name; };
extern const ButtonInfo kList[kButtons];

enum class Phase { Idle, Resting, Running };
enum class Centre { Unknown, Good, Slight, Bad };

struct Stick {
    int x = 0, y = 0;          // -128 a 127, 0 = centro
    int rest = -1;             // mayor distancia al centro sin tocarlo; -1 = sin medir
    uint32_t sectors = 0;      // direcciones en las que llego al borde
    int reached() const;
    Centre centre() const;
};

// Lo que se le manda al mando.
struct Output {
    uint8_t strong = 0, weak = 0;
    bool light = false;        // false = la luz del sistema
    uint8_t r = 0, g = 0, b = 0;
    bool operator!=(const Output &o) const;
};

struct State {
    Phase phase = Phase::Idle;
    input::Pad pad;            // ultima lectura
    uint32_t tested = 0, stuck = 0;
    Stick left, right;
    int maxL2 = 0, maxR2 = 0;
    int maxFingers = 0;
    int frames = 0, holding = 0;
    bool done = false;         // hay resultados de una prueba terminada
    Output output;

    bool active() const { return phase != Phase::Idle; }
};

void begin(State &s);
// Un cuadro de la prueba. true = cambio algo de lo que se ve.
bool update(State &s, const input::Pad &pad);
int testedCount(const State &s);
bool complete(const State &s);
std::string message(const State &s, perf::Tone *tone);

} // namespace padtest
