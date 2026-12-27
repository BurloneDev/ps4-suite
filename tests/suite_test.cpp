// Pruebas de PC de la union: pestañas, reparto de botones y permisos.
#include <filesystem>
#include <fstream>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "suite.h"

namespace fs = std::filesystem;
extern std::string g_root;
static int g_failures = 0, g_checks = 0;
#define CHECK(x) do { g_checks++; if (!(x)) { g_failures++; printf("FALLA %s:%d: %s\n", __FILE__, __LINE__, #x); } } while (0)

static uint8_t dev[fan::kTableSize];
static int writes = 0, temperature = 61;
static const fan::Backend kFan = {
    [](const char *) { return 3; },
    [](int, unsigned long r, void *a) {
        if (r == fan::kIoctlGetTable) memcpy(a, dev, sizeof dev);
        if (r == fan::kIoctlSetTable) { memcpy(dev, a, sizeof dev); writes++; }
        return 0;
    },
    [](int) {}, [] { return 5; }, [](int *t) { *t = temperature; return 0; }};
static bool quiet(int, const char *) { return true; }

int main() {
    using namespace suite;
    char dir[] = "/tmp/suiteXXXXXX";
    g_root = mkdtemp(dir);
    fs::create_directories(g_root + "/data/GoldHEN");
    fs::create_directories(g_root + "/user/app/CUSA08966");
    dev[5] = 79;
    {
        State s(kFan);
        start(s, 0, true);
        CHECK(s.tab == Temperature && s.thermal.temperature == 61 && !s.gamesLoaded);
        CHECK(!fs::exists(g_root + "/data/GoldHEN/plugins")); // abrir no instala nada
        handle(s, input::L2); handle(s, input::Cross);
        CHECK(dev[5] == 75 && writes == 1);
        // Cambiar de pestaña nunca aplica, borra ni activa nada.
        CHECK(handle(s, input::R1) == Job::LoadGames && s.tab == Fps);
        run(s, Job::LoadGames, quiet);
        CHECK(s.gamesLoaded && handle(s, input::Triangle) == Job::RescanGames);
        for (int t : {Status, Cleaning, Disk}) {
            CHECK(handle(s, input::R1) == (t == Disk ? Job::LoadSpace : Job::None) && s.tab == t && s.perf.tab == t - Status);
        }
        run(s, Job::LoadSpace, quiet); CHECK(s.space.loaded);
        CHECK(handle(s, input::R1) == Job::None && s.tab == Pad && !s.pad.active());
        CHECK(handle(s, input::R1) == Job::None && s.tab == System);
        CHECK(handle(s, input::R1) == Job::None && s.tab == Temperature && writes == 1);
        handle(s, input::L1); handle(s, input::L1);
        CHECK(handle(s, input::L1) == Job::None && s.tab == Disk && handle(s, input::Triangle) == Job::LoadSpace);
        CHECK(handle(s, input::Cross) == Job::Perf && s.perfJob == perf::Job::Bench);
        handle(s, input::L1);
        CHECK(handle(s, input::Cross) == Job::Perf && s.perfJob == perf::Job::Scan);
        handle(s, input::L1);
        CHECK(handle(s, input::Cross) == Job::Perf && s.perfJob == perf::Job::Ready);
        handle(s, input::Triangle); handle(s, input::L2);
        CHECK(writes == 1); // los botones de temperatura solo valen en su pestaña
        CHECK(handle(s, input::L1) == Job::None && s.tab == Fps); // no busca otra vez
        // L1 con otro boton a la vez: solo cambia de pestaña.
        handle(s, input::L1 | input::Cross | input::Triangle);
        CHECK(s.tab == Temperature && writes == 1);
        // Sin cambios no se pide redibujar; con otra temperatura, si.
        s.tab = Cleaning;
        dev[5] = 70; CHECK(refresh(s) && !refresh(s) && s.thermal.applied == 70);
        temperature = 85; CHECK(refresh(s) && s.alerting);
        temperature = 83; CHECK(refresh(s) && s.alerting); // margen: no parpadea
        temperature = 82; CHECK(refresh(s) && s.alerting); temperature = 81; CHECK(refresh(s) && !s.alerting);
        temperature = 61; refresh(s); CHECK(!refresh(s));
        s.tab = Status; CHECK(refresh(s));
        handle(s, input::L3); CHECK(s.stats.visible && s.tab == Status);
        handle(s, input::L3); CHECK(!s.stats.visible);
        // Circulo cierra primero la lista de parches.
        s.tab = Fps; s.fps.inPatches = true;
        CHECK(handle(s, input::Circle) == Job::None && !s.fps.inPatches);
        for (int t = 0; t < kTabs; t++) { s.tab = t; CHECK(handle(s, input::Circle) == Job::Exit); }
    }
    {
        // Al abrir aplica el ultimo umbral, salvo que se haya apagado.
        dev[5] = 79; writes = 0;
        State s(kFan); start(s, 0, true);
        CHECK(dev[5] == 75 && writes == 1 && s.thermal.selected == 75);
        State again(kFan); start(again, 0, true); CHECK(writes == 1); // ya estaba puesto
        s.tab = System; s.tools.row = tools::Remember; handle(s, input::Cross);
        dev[5] = 79; State off(kFan); start(off, 0, true); CHECK(dev[5] == 79 && writes == 1);
        s.gamesLoaded = true; s.tools.row = tools::Reset;
        CHECK(handle(s, input::Cross) == Job::Tools); run(s, Job::Tools, quiet); CHECK(!s.gamesLoaded);
        s.tab = System; s.tools.row = tools::Remember; handle(s, input::Cross);
        s.tab = Temperature; handle(s, input::L2); handle(s, input::Cross); CHECK(dev[5] == 75);
        dev[5] = 79; writes = 0;
    }
    {
        State s(kFan);
        start(s, -78, true); // sin permisos: aviso en todas, y nada de borrar
        CHECK(strstr(s.thermal.message, "GoldHEN") && s.perf.message.find("GoldHEN") == 0);
        run(s, handle(s, input::R1), quiet);
        CHECK(s.fps.message.find("GoldHEN no") == 0);
        CHECK(writes == 0 && dev[5] == 79);
        handle(s, input::R1);
        CHECK(handle(s, input::Cross) == Job::None);
    }
    fs::remove_all(g_root);
    printf("%d comprobaciones, %d fallas\n", g_checks, g_failures);
    return g_failures != 0;
}
