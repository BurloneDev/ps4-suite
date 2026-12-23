// Espacio que ocupa cada juego o app: base, actualizacion y contenido extra.
#pragma once
#include <stdint.h>
#include <string>
#include <vector>

namespace storage {

struct Usage {
    std::string id, title;
    uint64_t app = 0, patch = 0, extra = 0;
    uint64_t total() const { return app + patch + extra; }
};

struct State {
    bool loaded = false;
    std::vector<Usage> items; // de mayor a menor
    uint64_t total = 0;
    int row = 0;
};

void load(State &s);            // solo lee
void move(State &s, int step);

} // namespace storage
