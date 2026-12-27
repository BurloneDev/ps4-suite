// PS4 Suite: bucle principal a 60 Hz, con lecturas cada segundo.
#include <orbis/SystemService.h>
#include <algorithm>

#include "input.h"
#include "os.h"
#include "platform.h"
#include "suite.h"
#include "ui.h"

namespace {

double msSince(uint64_t start) { return (os::uptimeUs() - start) / 1000.0; }

void draw(suite::State &s) {
    const uint64_t start = os::uptimeUs();
    Canvas c = platform::canvas();
    drawScreen(c, s);
    const uint64_t drawn = os::uptimeUs();
    platform::present();
    s.stats.drawMs = (drawn - start) / 1000.0;
    s.stats.presentMs = msSince(drawn);
    s.stats.worstMs = std::max(s.stats.worstMs, s.stats.drawMs + s.stats.presentMs);
    s.stats.frames++;
}

void drawJob(const suite::State &s, const char *text, int percent, const char *note) {
    Canvas c = platform::canvas();
    drawScreen(c, s);
    drawBusy(c, text, percent, note);
    platform::present();
}

void runJob(suite::State &s, suite::Job job, input::Input &in) {
    drawJob(s, suite::busyText(s, job), -1, "");
    int shown = -1;
    const uint64_t start = os::uptimeUs();
    suite::run(s, job, [&](int percent, const char *phase) {
        if (percent != shown)
            drawJob(s, phase, percent, "Círculo: cancelar");
        shown = percent;
        return !(in.update(platform::readPad().buttons) & input::Circle);
    });
    if (job == suite::Job::LoadGames || job == suite::Job::RescanGames)
        s.stats.scanMs = msSince(start);
}

} // namespace

int main() {
    const uint64_t opened = os::uptimeUs();
    if (!platform::initVideo())
        platform::exitApp();
    sceSystemServiceHideSplashScreen();
    const bool padOk = platform::initPad();

    suite::State state(platform::fanBackend());
    suite::start(state, platform::requestPrivileges(), padOk);
    input::Input in;
    uint64_t lastRead = os::uptimeUs();
    state.stats.startMs = msSince(opened);
    draw(state);
    for (;;) {
        const input::Pad pad = platform::readPad();
        const uint32_t pressed = in.update(pad.buttons);
        // Durante la prueba del mando ningun boton hace otra cosa.
        const bool testing = state.pad.active();
        bool changed = pressed != 0;
        if (testing) {
            const padtest::Output before = state.pad.output;
            changed = padtest::update(state.pad, pad) || changed;
            if (before != state.pad.output)
                platform::setPadOutput(state.pad.output);
        }
        const suite::Job job = testing ? suite::Job::None : suite::handle(state, pressed);
        if (job == suite::Job::Exit)
            break;
        if (job != suite::Job::None)
            runJob(state, job, in);
        const uint64_t now = os::uptimeUs();
        if (now - lastRead >= 1000000) {
            changed = suite::refresh(state) || changed;
            uint64_t total = 0, available = 0;
            if (state.stats.visible && os::appMemory(&total, &available))
                state.stats.appMemory = total - available;
            lastRead = now;
        }
        if (changed) // si nada cambia, no se dibuja
            draw(state);
        platform::sleepFrame();
    }
    state.fan.close();
    platform::exitApp(); // el umbral aplicado se conserva
}
