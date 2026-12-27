// Une los modulos: que pestaña se ve y a quien va cada boton.
#pragma once
#include <stdint.h>
#include "fan_control.h"
#include "fps_state.h"
#include "pad_test.h"
#include "perf_state.h"
#include "storage.h"
#include "thermal_state.h"
#include "tools_state.h"

namespace suite {

enum Tab { Temperature, Fps, Status, Cleaning, Disk, Pad, System, kTabs };

// Trabajos lentos: main.cpp dibuja un aviso y despues llama a run().
enum class Job { None, LoadGames, RescanGames, LoadSpace, Perf, Tools, Exit };

// Lo que tarda la propia app, medido en la consola. Se ve con L3.
struct Stats {
    bool visible = false;
    double startMs = 0, drawMs = 0, presentMs = 0, scanMs = 0;
    double worstMs = 0;  // dibujo y envio mas lentos
    int frames = 0;      // pantallas dibujadas desde que se abrio
    uint64_t appMemory = 0;
};

struct State {
    explicit State(const fan::Backend &backend) : fan(backend) {}
    int tab = Temperature;
    fan::Controller fan;
    thermal::State thermal;
    fps::State fps;
    bool gamesLoaded = false; // se buscan al entrar por primera vez a 60 FPS
    perf::State perf;
    perf::Job perfJob = perf::Job::None;
    storage::State space;     // se calcula al entrar por primera vez a Disco
    tools::State tools;
    padtest::State pad;
    bool alerting = false;    // la CPU paso la temperatura de alerta
    int privilegeError = 0;
    Stats stats;
};

void start(State &s, int privilegeError, bool padOk);
// Lecturas de cada segundo. true = cambio algo de lo que se ve.
bool refresh(State &s);
Job handle(State &s, uint32_t pressed);
const char *busyText(const State &s, Job j);
void run(State &s, Job j, const bench::Progress &progress);

} // namespace suite
