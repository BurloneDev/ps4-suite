// Pruebas de PC del test de mando, con lecturas simuladas.
#include <math.h>
#include <stdio.h>
#include <vector>
#include "pad_test.h"
#include "ui.h"

using namespace padtest;
static int g_failures = 0, g_checks = 0;
#define CHECK(x) do { g_checks++; if (!(x)) { g_failures++; printf("FALLA %s:%d: %s\n", __FILE__, __LINE__, #x); } } while (0)

static input::Pad idle() { input::Pad p; p.connected = true; return p; }
static void feed(State &s, const input::Pad &p, int n = 1) { while (n--) update(s, p); }
static State running(const input::Pad &rest = idle()) { State s; begin(s); feed(s, rest, kRestFrames); return s; }
static std::string text(const State &s, perf::Tone *t = nullptr) { perf::Tone x; return message(s, t ? t : &x); }
static bool has(const std::string &s, const char *w) { return s.find(w) != std::string::npos; }

static void testRest() {
    State s; CHECK(!s.active() && !update(s, idle()));
    begin(s); feed(s, idle(), kRestFrames - 1); CHECK(s.phase == Phase::Resting);
    CHECK(update(s, idle()) && s.phase == Phase::Running && s.stuck == 0 && s.left.rest == 0 && s.left.centre() == Centre::Good);
    CHECK(!update(s, idle())); // quieto: no se vuelve a dibujar

    input::Pad p = idle(); p.lx = 128 + 18; p.ry = 128 - 60;
    s = running(p); perf::Tone t;
    CHECK(s.left.centre() == Centre::Slight && s.right.centre() == Centre::Bad);
    CHECK(has(text(s, &t), "derecho") && t == perf::Tone::Warning);
    // X se suelta al empezar: no cuenta como atascado. R1 mantenido si.
    begin(s); p = idle(); p.buttons = input::Cross | input::R1; feed(s, p, 10);
    p.buttons = input::R1; feed(s, p, kRestFrames - 10);
    CHECK(s.stuck == input::R1 && has(text(s), "atascado: R1"));
    feed(s, p, 5); CHECK(!(s.tested & input::R1));
}

static void testButtonsAndExit() {
    for (uint32_t exit : {input::Circle, input::Options}) {
        State s = running(); input::Pad p = idle();
        for (const ButtonInfo &b : kList) { p.buttons = b.bit; feed(s, p); p.buttons = 0; feed(s, p); }
        CHECK(testedCount(s) == kButtons && s.active()); // pulsar no termina
        p.buttons = exit; feed(s, p, kHoldFrames - 1); CHECK(s.active() && has(text(s), "Sigue"));
        p.buttons = 0; feed(s, p); p.buttons = exit; feed(s, p, kHoldFrames - 1); CHECK(s.active()); // soltar reinicia
        p.l2 = 200; feed(s, p); CHECK(!s.active() && s.done && s.tested && !(s.output != Output())); // no queda vibrando
    }
    // Un Circulo atascado no cierra la prueba; Options si.
    input::Pad p = idle(); p.buttons = input::Circle;
    State s = running(p); feed(s, p, 3 * kHoldFrames); CHECK(s.active());
    p.buttons |= input::Options; feed(s, p, kHoldFrames); CHECK(!s.active());
    CHECK(has(text(s), "atascado: Círculo"));
}

static void testAnalog() {
    State s = running(); input::Pad p = idle();
    p.lx = 200; feed(s, p); CHECK(s.left.reached() == 0); // a medias no es el borde
    for (int i = 0; i < 360; i++) {
        const double a = i * M_PI / 180;
        p.lx = uint8_t(lround(127.5 + 127 * cos(a))); p.ly = uint8_t(lround(127.5 + 127 * sin(a)));
        p.rx = uint8_t(lround(127.5 + 127 * cos(-a))); p.ry = a < M_PI ? 128 : uint8_t(lround(127.5 + 127 * sin(-a)));
        feed(s, p);
    }
    CHECK(s.left.reached() == kSectors && s.right.reached() > 8 && s.right.reached() < kSectors);
    p = idle(); p.l2 = 255; p.r2 = 90; feed(s, p);
    CHECK(s.output.strong == 255 && s.output.weak == 90 && !s.output.light && s.maxL2 == 255 && s.maxR2 == 90);
    p = idle(); p.buttons = input::Circle; feed(s, p); CHECK(s.output.light && s.output.r == 255 && s.output.strong == 0);
    feed(s, idle()); CHECK(!(s.output != Output()));
    p = idle(); p.fingers = 2; feed(s, p); CHECK(s.maxFingers == 2 && !complete(s));
    // Mando desconectado: se para la vibracion y no se mide nada.
    p = idle(); p.r2 = 255; feed(s, p); const uint32_t tested = s.tested;
    perf::Tone t; CHECK(update(s, input::Pad()) && !(s.output != Output()) && s.tested == tested);
    CHECK(has(text(s, &t), "desconectado") && t == perf::Tone::Bad && s.active());
    p = idle(); for (int i = 0; i < 360; i++) { p.rx = uint8_t(lround(127.5 + 127 * cos(i * M_PI / 180))); p.ry = uint8_t(lround(127.5 + 127 * sin(i * M_PI / 180))); feed(s, p); }
    p = idle(); for (const ButtonInfo &b : kList) { p.buttons = b.bit; feed(s, p); }
    feed(s, idle()); CHECK(complete(s) && has(text(s, &t), "Todo responde") && t == perf::Tone::Good);
}

// La pestaña dentro de la suite, y el dibujo con valores extremos.
static void testSuite() {
    static const fan::Backend none = {[](const char *) { return -1; }, [](int, unsigned long, void *) { return -1; },
                                      [](int) {}, [] { return 5; }, [](int *t) { *t = 60; return 0; }};
    suite::State s(none); s.tab = suite::Pad;
    CHECK(suite::handle(s, input::Cross) == suite::Job::None && s.pad.active());
    static std::vector<uint32_t> px(Canvas::kWidth * Canvas::kHeight); Canvas c(px.data(), Canvas::kWidth);
    for (int v : {0, 255}) {
        input::Pad p = idle(); p.lx = p.ly = p.rx = p.ry = p.l2 = p.r2 = uint8_t(v); p.buttons = v ? ~0u : 0;
        p.fingers = 2; p.touch[0] = {0, 0}; p.touch[1] = {65535, 65535};
        feed(s.pad, p, kRestFrames + 2); drawScreen(c, s);
    }
    s.pad = padtest::State(); CHECK(suite::handle(s, input::R1) == suite::Job::None && s.tab == suite::System);
    s.tab = suite::Pad; CHECK(suite::handle(s, input::Circle) == suite::Job::Exit);
}

int main() {
    testRest(); testButtonsAndExit(); testAnalog(); testSuite();
    printf("%d comprobaciones, %d fallas\n", g_checks, g_failures);
    return g_failures != 0;
}
