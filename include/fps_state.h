// Pestaña 60 FPS: estado y reglas, sin nada de la consola: se prueba en PC.
#pragma once
#include <stdint.h>
#include <string>
#include <vector>
#include "game_scanner.h"
#include "input.h"

namespace fps {

enum class MessageKind { Info, Good, Bad };

// Perfiles por juego: 0 = original, sin parche de FPS.
constexpr int kProfiles[] = {0, 60};

struct State {
    std::vector<Game> games;
    int game = 0, patch = 0;
    bool inPatches = false;   // el foco esta en el panel derecho
    bool noDatabase = false;  // no hay parches ni en la app ni en la consola
    patches::PluginState gamePatch, fliprate;
    std::string message;
    MessageKind kind = MessageKind::Info;

    Game *current() { return games.empty() ? nullptr : &games[game]; }
    const Game *current() const { return games.empty() ? nullptr : &games[game]; }
};

bool profileAvailable(const Game &g, int fps);
int currentProfile(const Game &g);

void start(State &s);
void rescan(State &s);                      // importa del USB y vuelve a leer todo
bool handle(State &s, uint32_t actions);    // false = Circulo sin nada que cerrar

} // namespace fps
