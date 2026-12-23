// Juegos instalados en el disco interno y en almacenamiento extendido.
#pragma once
#include <string>
#include <vector>
#include "patch_manager.h"

struct Game {
    std::string id, title, version;
    std::vector<patches::Patch> patches; // solo los de esta version
    std::string otherVersions;           // versiones con parche, si no hay para esta
    bool anyEnabled() const;
};

// Primero los que tienen parche de FPS, luego los demas; por nombre.
std::vector<Game> scanGames();
// Nombre de un juego o app instalado bajo root; vacio si no se puede leer.
std::string gameTitle(const std::string &root, const std::string &id);
