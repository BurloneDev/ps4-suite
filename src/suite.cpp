#include "suite.h"

#include <stdio.h>
#include "os.h"

namespace suite {
namespace {

std::string privilegeMessage(int error) {
    return "GoldHEN no dio permisos (error " + std::to_string(error) +
           "). Carga GoldHEN y abre la app de nuevo.";
}

Job changeTab(State &s, int step) {
    s.tab = (s.tab + step + kTabs) % kTabs;
    if (s.tab >= Status && s.tab <= Disk) {
        static const char *const kWelcome[] = {"Pulsa X para preparar la consola antes de jugar.",
                                               "Pulsa X para buscar qué se puede limpiar.",
                                               "Pulsa X para medir la velocidad del disco."};
        s.perf.tab = s.tab - Status;
        if (s.perf.privileged && (s.perf.tab != perf::Cleaning || !s.perf.scanned))
            s.perf.say(perf::Tone::Info, kWelcome[s.perf.tab]);
        else if (s.perf.privileged)
            s.perf.say(perf::Tone::Info, "El último escaneo sigue en pantalla.");
    }
    refresh(s);
    if (s.tab == Fps && !s.gamesLoaded)
        return Job::LoadGames;
    return s.tab == Disk && !s.space.loaded ? Job::LoadSpace : Job::None;
}

void updateAlert(State &s) {
    constexpr int kMargin = 3; // para que no parpadee cerca del limite
    const int limit = s.tools.settings.alert, t = s.thermal.temperature;
    s.alerting = limit && t >= (s.alerting ? limit - kMargin : limit);
}

// Al abrir: deja el umbral como la ultima vez.
void applyRemembered(State &s) {
    const settings::Data &d = s.tools.settings;
    if (d.remember && d.target && s.thermal.device == fan::Result::Ok && s.thermal.applied != d.target)
        thermal::applyTarget(s.thermal, s.fan, d.target, "Umbral recordado: %d °C, aplicado al abrir");
}

} // namespace

void start(State &s, int privilegeError, bool padOk) {
    s.privilegeError = privilegeError;
    thermal::start(s.thermal, s.fan);
    perf::start(s.perf, privilegeError, padOk);
    tools::start(s.tools, privilegeError == 0);
    if (privilegeError == 0)
        applyRemembered(s);
    refresh(s);
    std::string problem;
    if (privilegeError != 0)
        problem = privilegeMessage(privilegeError);
    else if (!padOk)
        problem = "No se pudo abrir el mando.";
    if (!problem.empty()) {
        s.thermal.messageKind = thermal::MessageKind::Bad;
        snprintf(s.thermal.message, sizeof s.thermal.message, "%s", problem.c_str());
    }
}

bool refresh(State &s) {
    // La temperatura se ve en la cabecera de todas las pestañas. El disco y la
    // RAM, solo en Estado.
    bool changed = thermal::refresh(s.thermal, s.fan);
    const bool point = s.thermal.history.add(os::uptimeUs() / 1000000, s.thermal.temperature);
    changed = changed || (point && s.tab == Temperature); // el grafico avanza cada 2 s
    const bool alerting = s.alerting;
    updateAlert(s);
    changed = changed || s.alerting != alerting;
    if (s.tab == System)
        changed = tools::refresh(s.tools) || changed;
    if (s.tab == Status) {
        perf::refresh(s.perf);
        changed = true; // el tiempo encendida avanza cada segundo
    }
    return changed;
}

Job handle(State &s, uint32_t pressed) {
    if (pressed & input::L3)
        s.stats.visible = !s.stats.visible;
    if (pressed & input::L1)
        return changeTab(s, -1);
    if (pressed & input::R1)
        return changeTab(s, 1);
    if (s.tab == Fps) {
        if (pressed & input::Triangle)
            return Job::RescanGames;
        return fps::handle(s.fps, pressed) ? Job::None : Job::Exit;
    }
    if (pressed & input::Circle)
        return Job::Exit;
    if (s.tab == Temperature) {
        thermal::handle(s.thermal, s.fan, pressed);
        if ((pressed & (input::Cross | input::Triangle)) && s.privilegeError == 0 &&
            s.thermal.messageKind == thermal::MessageKind::Good)
            tools::remember(s.tools, s.thermal.applied);
        return Job::None;
    }
    if (s.tab == Pad) {
        if (pressed & input::Cross)
            padtest::begin(s.pad);
        return Job::None;
    }
    if (s.tab == System) {
        const bool job = tools::handle(s.tools, pressed);
        updateAlert(s);
        return job ? Job::Tools : Job::None;
    }
    if (s.tab == Disk) {
        if (pressed & input::Triangle)
            return Job::LoadSpace;
        if (pressed & (input::Up | input::Down))
            storage::move(s.space, pressed & input::Down ? 1 : -1);
    }
    s.perfJob = perf::handle(s.perf, pressed);
    return s.perfJob == perf::Job::None ? Job::None : Job::Perf;
}

const char *busyText(const State &s, Job j) {
    switch (j) {
    case Job::LoadGames: return "Buscando juegos…";
    case Job::RescanGames: return "Importando y buscando…";
    case Job::LoadSpace: return "Calculando el espacio…";
    case Job::Tools: return tools::busyText(s.tools);
    case Job::Perf: return perf::busyText(s.perfJob);
    default: return "";
    }
}

void run(State &s, Job j, const bench::Progress &progress) {
    if (j == Job::Perf) {
        perf::run(s.perf, s.perfJob, progress);
        return;
    }
    if (j == Job::LoadSpace) {
        storage::load(s.space);
        return;
    }
    if (j == Job::Tools) {
        if (tools::run(s.tools, s.thermal, s.fan))
            s.gamesLoaded = false; // la pestaña 60 FPS los lee de nuevo
        updateAlert(s);
        return;
    }
    if (j == Job::LoadGames)
        fps::start(s.fps);
    else if (j == Job::RescanGames)
        fps::rescan(s.fps);
    else
        return;
    s.gamesLoaded = true;
    if (s.privilegeError != 0) {
        s.fps.kind = fps::MessageKind::Bad;
        s.fps.message = privilegeMessage(s.privilegeError);
    }
}

} // namespace suite
