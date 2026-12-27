// Dibuja las pantallas con datos simulados.
#include <math.h>
#include <stdio.h>
#include <vector>
#include "ui.h"

static std::vector<uint32_t> px(Canvas::kWidth * Canvas::kHeight);
static void save(const char *name) {
    FILE *f = fopen((std::string("build/") + name + ".ppm").c_str(), "wb");
    if (!f) return;
    fprintf(f, "P6 %d %d 255\n", Canvas::kWidth, Canvas::kHeight);
    for (uint32_t p : px) { const uint8_t c[] = {uint8_t(p), uint8_t(p >> 8), uint8_t(p >> 16)}; fwrite(c, 1, 3, f); }
    fclose(f);
}
static patches::Patch patch(const char *name, int fps, bool on, const char *note = "") {
    patches::Patch p;
    p.name = name; p.fps = fps; p.enabled = on; p.note = note; p.author = "autor"; p.elf = "eboot.bin";
    p.highlighted = fps != 0;
    return p;
}
int main() {
    Canvas c(px.data(), Canvas::kWidth);
    static const fan::Backend none = {};
    suite::State s(none);
    s.thermal.device = fan::Result::Ok;
    s.thermal.temperature = 69; s.thermal.applied = 79; s.thermal.selected = 70;
    snprintf(s.thermal.message, sizeof s.thermal.message, "Pulsa X para aplicar 70 °C");
    for (int i = 0; i < 260; i++) s.thermal.history.add(1000 + i * 2, i < 60 ? 52 + i / 8 : i < 200 ? 60 + (i - 60) / 12 + i % 7 / 5 : 70 + (i / 9) % 3 - 1);
    s.thermal.history.add(1000 + 260 * 2, 69);
    drawScreen(c, s); save("temperatura");
    s.alerting = true; s.thermal.temperature = 86; drawScreen(c, s); save("alerta"); s.alerting = false; s.thermal.temperature = 69;

    s.stats = {true, 412, 6.2, 4.1, 830, 14.8, 57, 96ull << 20}; drawScreen(c, s); save("medidas"); s.stats.visible = false;
    s.tab = suite::Fps;
    s.fps.gamePatch = {true, true}; s.fps.fliprate = {true, false};
    const char *names[] = {"Days Gone", "God of War", "Grand Theft Auto V", "Lies of P", "Shadow of the Colossus",
                           "Bloodborne", "Elden Ring", "The Last of Us Remastered"};
    for (int i = 0; i < 8; i++) {
        Game g;
        g.id = "CUSA0000" + std::to_string(i); g.title = names[i]; g.version = "01.81";
        if (i < 5) g.patches = {patch("60 FPS", 60, i == 0, "Nota larga del autor para ver que el texto se reparte bien en varias líneas y no se sale del panel de la derecha en ningún caso, aunque ocupe bastante espacio en la pantalla."),
                                patch("Resolution Patch (720p)", 0, i == 0), patch("Skip Logos", 0, false),
                                patch("Disable Motion Blur", 0, false), patch("Disable TAA", 0, false), patch("Debug Menu", 0, false)};
        else if (i < 7) g.otherVersions = "01.09";
        s.fps.games.push_back(g);
    }
    s.fps.message = "8 juegos: 5 con 60 FPS, 0 con otros parches y 2 con parches solo para otra versión.";
    drawScreen(c, s); save("fps");
    s.fps.inPatches = true; s.fps.patch = 5; drawScreen(c, s); save("fps_parches");
    {
        fps::State sin; sin.gamePatch = {true, false}; sin.fliprate = {true, false}; sin.noDatabase = true;
        Game g; g.id = "CUSA00000"; g.title = "Days Gone"; g.version = "01.81"; sin.games = {g};
        sin.kind = fps::MessageKind::Bad; sin.message = "Falta la base de parches. Impórtala desde un USB con Triángulo.";
        std::swap(s.fps, sin); drawScreen(c, s); save("fps_sin_base"); std::swap(s.fps, sin);
    }
    s.fps.inPatches = false; s.fps.game = 6; drawScreen(c, s); save("fps_otra");
    drawBusy(c, "Buscando juegos…"); save("buscando");

    s.tab = suite::Status;
    perf::State &p = s.perf;
    p.privileged = true;
    p.system.diskOk = p.system.memoryOk = true;
    p.system.diskTotal = 407ull << 30; p.system.diskFree = 96ull << 30; p.system.diskUsed = 311ull << 30;
    p.system.memTotal = 8ull << 30; p.system.memFree = 2900ull << 20; p.system.uptimeSeconds = 94523;
    p.say(perf::Tone::Info, "Pulsa X para preparar la consola antes de jugar.");
    drawScreen(c, s); save("estado");
    p.ready = {true, true, {348ull << 20, 27, 0}};
    p.say(perf::Tone::Good, "Todo en orden. Sal con Círculo y abre tu juego.");
    drawScreen(c, s); save("listo");
    s.tab = suite::Cleaning; p.tab = perf::Cleaning;
    p.scanned = true; p.selected[1] = false; p.row = 1;
    p.scan.groups[0] = {340ull << 20, 21, 5}; p.scan.groups[1] = {58ull << 20, 312, 0}; p.scan.groups[2] = {3ull << 20, 6, 1};
    p.scan.items.push_back({"/data/GoldHEN/a.log", 1, cleaner::GoldhenLogs});
    p.say(perf::Tone::Info, "Escaneo listo. Todavía no se ha borrado nada.");
    drawScreen(c, s); save("limpieza");
    s.tab = suite::Pad;
    drawScreen(c, s); save("mando_inicio");
    padtest::begin(s.pad);
    input::Pad q; q.connected = true; q.lx = 131; q.ry = 125;
    for (int i = 0; i < padtest::kRestFrames; i++) padtest::update(s.pad, q);
    for (int i = 0; i < 17; i++) { const double a = i * 6.2832 / 24; q.lx = uint8_t(128 + 126 * cos(a)); q.ly = uint8_t(128 + 126 * sin(a)); padtest::update(s.pad, q); }
    q.buttons = input::L1 | input::R1 | input::Up | input::Triangle | input::Square | input::L3 | input::R2; padtest::update(s.pad, q);
    q.buttons = input::Cross | input::L2; q.l2 = 190; q.lx = 200; q.ly = 70; q.fingers = 2; q.touch[0] = {600, 300}; q.touch[1] = {1400, 640}; padtest::update(s.pad, q);
    drawScreen(c, s); save("mando"); s.pad = padtest::State();
    s.tab = suite::System;
    s.tools.info = {"CUH-2215B", "14.02", "192.168.1.20", {{"/mnt/usb0", {31ull << 30, 3ull << 30, 28ull << 30}, true}}};
    s.tools.settings.target = 70; s.tools.canUndo = true; s.tools.row = tools::Reset;
    drawScreen(c, s); save("sistema");
    s.space.loaded = true;
    for (int i = 0; i < 9; i++) { storage::Usage u; u.id = "CUSA0000" + std::to_string(i); u.title = i < 8 ? names[i] : "PS4 Suite"; u.app = (80ull - i * 9) << 30; u.patch = (12ull - i) << 30; u.extra = i % 2 ? 900ull << 20 : 0; s.space.total += u.total(); s.space.items.push_back(u); }
    s.tab = suite::Disk; p.tab = perf::Disk;
    drawScreen(c, s); drawBusy(c, "Midiendo escritura…", 25, "Círculo: cancelar"); save("midiendo");
    p.benchDone = true; p.bench = {bench::Status::Ok, 88.4, 96.1, 9.7, true};
    p.say(perf::Tone::Good, "Prueba terminada. El archivo temporal ya se borró.");
    drawScreen(c, s); save("disco");
}
