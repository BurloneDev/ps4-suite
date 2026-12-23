// Pestaña Sistema: ficha de la consola, ajustes de la suite y respaldo.
#pragma once
#include <stdint.h>
#include <string>
#include <vector>
#include "fan_control.h"
#include "os.h"
#include "settings.h"
#include "thermal_state.h"

namespace tools {

struct Usb {
    std::string root; // /mnt/usb0
    os::Space space;
    bool hasBackup;
    bool operator==(const Usb &o) const {
        return root == o.root && space.available == o.space.available && hasBackup == o.hasBackup;
    }
};

struct Info {
    std::string model, firmware, ip;
    std::vector<Usb> usb;
};

enum Row { Remember, Alert, Save, Restore, Reset, Undo, kRows };
enum class Tone { Info, Good, Bad };

struct State {
    settings::Data settings;
    Info info;
    int row = Remember;
    bool canUndo = false;
    bool writable = false; // con permisos de GoldHEN
    std::string message = "Elige una opción con la cruceta.";
    Tone tone = Tone::Info;
};

void start(State &s, bool writable);
bool refresh(State &s); // IP y USB; true = cambio algo
// true = la opcion elegida es un trabajo para run().
bool handle(State &s, uint32_t pressed);
const char *busyText(const State &s);
// true = pudieron cambiar los parches: hay que volver a leer los juegos.
bool run(State &s, thermal::State &t, fan::Controller &fc);

// Guarda el umbral recien aplicado, para la proxima vez.
void remember(State &s, int target);

} // namespace tools
