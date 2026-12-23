// Pruebas de PC de ajustes, respaldo, espacio por juego e historial.
#include <filesystem>
#include <fstream>
#include <map>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "backup.h"
#include "files.h"
#include "patch_manager.h"
#include "storage.h"
#include "tools_state.h"

namespace fs = std::filesystem;
extern std::string g_root;
extern bool g_failWrites;
namespace os { extern std::map<std::string, Space> g_mounts; extern std::string g_ip; }
static int g_failures = 0, g_checks = 0;
#define CHECK(x) do { g_checks++; if (!(x)) { g_failures++; printf("FALLA %s:%d: %s\n", __FILE__, __LINE__, #x); } } while (0)

static uint8_t dev[fan::kTableSize];
static const fan::Backend kFan = {
    [](const char *) { return 3; },
    [](int, unsigned long r, void *a) {
        if (r == fan::kIoctlGetTable) memcpy(a, dev, sizeof dev);
        if (r == fan::kIoctlSetTable) memcpy(dev, a, sizeof dev);
        return 0;
    },
    [](int) {}, [] { return 5; }, [](int *t) { *t = 61; return 0; }};

static void put(const std::string &path, const std::string &data) {
    fs::create_directories(fs::path(g_root + path).parent_path());
    std::ofstream(g_root + path, std::ios::binary) << data;
}
static std::string get(const std::string &path) { std::string s; files::read(path, &s); return s; }
static const std::string kA = "0x00000000000000aa.txt", kB = "0x00000000000000bb.txt", kC = "0x00000000000000cc.txt";
static std::string patch(const std::string &n) { return get("/data/GoldHEN/patches/settings/" + n); }
static void fresh() {
    g_failWrites = false; os::g_mounts.clear(); os::g_ip.clear();
    fs::remove_all(g_root); fs::create_directories(g_root + "/data/GoldHEN");
    patches::ensureFolders();
    put("/data/GoldHEN/patches/settings/" + kA, "1\n");
    put("/data/GoldHEN/patches/settings/" + kB, "0\n");
    put("/data/GoldHEN/plugins.ini", "[default]\n/data/GoldHEN/plugins/game_patch.prx\n/data/GoldHEN/plugins/otro.prx\n");
    memset(dev, 0, sizeof dev); dev[5] = 70;
}

static void testSettings() {
    using namespace settings;
    fresh();
    CHECK(load() == Data()); // sin archivo: valores por defecto
    Data d; d.remember = false; d.target = 65; d.alert = 0;
    CHECK(save(d) && load() == d);
    g_failWrites = true; CHECK(save(d)); d.target = 70; CHECK(!save(d)); // igual no escribe
    CHECK(parse("umbral=59\nalerta=200\nrecordar=1").target == 0 && parse("umbral=80").target == 0);
    CHECK(parse("alerta=71").alert == 85 && parse("umbral=79\r\n").target == 79 && parse("====\n\n=").alert == 85);
    int a = 0; for (int want : {70, 75, 80, 85, 90, 95, 0}) { a = nextAlert(a, 1); CHECK(a == want); }
    CHECK(nextAlert(0, -1) == 95 && nextAlert(70, -1) == 0);
}

static void testArchive() {
    using namespace backup;
    fresh();
    put("/data/GoldHEN/patches/xml/CUSA00001.xml", std::string("<x>\n\0binario</x>", 16));
    settings::Data d; d.target = 65;
    const std::string packed = pack(collect(d, true));
    Archive a;
    CHECK(unpack(packed, &a) && a.settings == d && a.hasPlugins && a.enabled.size() == 1 && a.enabled.count(kA));
    CHECK(a.xml.size() == 1 && a.xml["CUSA00001.xml"].size() == 16 && pack(a) == packed);
    for (size_t n = 0; n < packed.size(); n++) { // cortado o con un byte cambiado: se rechaza
        std::string bad = packed; bad[n] ^= 1;
        CHECK(!unpack(packed.substr(0, n), &a) && !unpack(bad, &a));
    }
    // Nombres con rutas raras: rechazados aunque la suma sea correcta.
    for (const char *name : {"../../../user/x.txt", "0x../../../plugins.ini", "CUSA00001.xml"}) {
        Archive evil; evil.enabled.insert(name); CHECK(!unpack(pack(evil), &a));
        Archive evil2; evil2.xml[std::string("../") + name] = "x"; CHECK(!unpack(pack(evil2), &a));
    }
}

static void testTools() {
    using namespace tools;
    fresh();
    thermal::State t; fan::Controller fc(kFan); thermal::start(t, fc);
    State s; start(s, true); refresh(s);
    CHECK(s.info.firmware == "14.02" && s.info.usb.empty() && !s.canUndo);
    s.row = Save; CHECK(handle(s, input::Cross)); CHECK(!run(s, t, fc) && s.tone == Tone::Bad); // sin USB

    os::g_mounts["/mnt/usb0"] = {8ull << 30, 1ull << 30, 7ull << 30}; fs::create_directories(g_root + "/mnt/usb0");
    os::g_ip = "192.168.1.20";
    CHECK(refresh(s) && !refresh(s) && s.info.usb.size() == 1 && !s.info.usb[0].hasBackup);
    s.row = Restore; run(s, t, fc); CHECK(s.tone == Tone::Bad && !s.canUndo);
    s.row = Save; run(s, t, fc); CHECK(s.tone == Tone::Good && s.info.usb[0].hasBackup);

    // Un solo paso a Original, y deshacer.
    s.row = Reset; CHECK(handle(s, input::Cross) && run(s, t, fc));
    CHECK(s.tone == Tone::Good && dev[5] == 79 && patch(kA) == "0\n" && patch(kB) == "0\n" && s.settings.target == 79);
    CHECK(get("/data/GoldHEN/plugins.ini").find("\n/data/GoldHEN/plugins/game_patch.prx") != std::string::npos);
    s.row = Undo; CHECK(handle(s, input::Cross) && run(s, t, fc));
    CHECK(dev[5] == 70 && t.applied == 70 && patch(kA) == "1\n" && s.settings.target == 70);

    // Restaurar deja exactamente los parches del respaldo y respeta otros plugins.
    put("/data/GoldHEN/patches/settings/" + kA, "0\n"); put("/data/GoldHEN/patches/settings/" + kC, "1\n");
    put("/data/GoldHEN/plugins.ini", "[default]\n;/data/GoldHEN/plugins/game_patch.prx\n/data/GoldHEN/plugins/nuevo.prx\n");
    dev[5] = 75; thermal::refresh(t, fc);
    s.row = Restore; run(s, t, fc);
    CHECK(s.tone == Tone::Good && patch(kA) == "1\n" && patch(kC) == "0\n" && dev[5] == 70);
    const std::string ini = get("/data/GoldHEN/plugins.ini");
    CHECK(patches::pluginActive(ini, "game_patch.prx") && patches::pluginActive(ini, "nuevo.prx") && !patches::pluginActive(ini, "otro.prx"));

    // Consola vacia: el respaldo repone todo.
    const std::string saved = get("/mnt/usb0/PS4Suite/respaldo.psb");
    fresh(); fs::remove_all(g_root + "/data/GoldHEN"); put("/mnt/usb0/PS4Suite/respaldo.psb", saved);
    os::g_mounts["/mnt/usb0"] = {8, 1, 7};
    run(s, t, fc); CHECK(s.tone == Tone::Good && patch(kA) == "1\n" && patches::pluginActive(get("/data/GoldHEN/plugins.ini"), "otro.prx"));

    // Respaldo dañado o disco que no deja escribir: no cambia nada.
    put("/mnt/usb0/PS4Suite/respaldo.psb", saved.substr(0, saved.size() / 2)); put("/data/GoldHEN/patches/settings/" + kC, "1\n");
    run(s, t, fc); CHECK(s.tone == Tone::Bad && patch(kC) == "1\n");
    g_failWrites = true; s.row = Reset; run(s, t, fc);
    CHECK(s.tone == Tone::Bad && patch(kC) == "1\n" && dev[5] == 70);
    g_failWrites = false;

    s.row = Alert; handle(s, input::Right); CHECK(s.settings.alert == 90 && settings::load().alert == 90);
    State denied; start(denied, false);
    for (int r = 0; r < kRows; r++) { denied.row = r; CHECK(!handle(denied, input::Cross)); }
}

static void testStorage() {
    fresh();
    put("/user/app/CUSA00001/app.pkg", std::string(1000, 'a')); put("/user/app/CUSA00001/app.json", "12345");
    put("/user/patch/CUSA00001/patch.pkg", std::string(500, 'a')); put("/user/addcont/CUSA00001/DLC1/ac.pkg", std::string(200, 'a'));
    put("/user/app/CUSA00002/app.pkg", std::string(4000, 'a')); put("/mnt/ext0/user/app/CUSA00003/app.pkg", std::string(9000, 'a'));
    put("/user/app/basura/app.pkg", "x");
    storage::State s; storage::load(s);
    CHECK(s.loaded && s.items.size() == 3 && s.items[0].id == "CUSA00003" && s.items[1].id == "CUSA00002");
    CHECK(s.items[2].app == 1005 && s.items[2].patch == 500 && s.items[2].extra == 200 && s.total == 14705);
    storage::move(s, -1); CHECK(s.row == 2); storage::move(s, 1); CHECK(s.row == 0);
    fs::remove_all(g_root + "/user"); fs::remove_all(g_root + "/mnt"); storage::load(s); storage::move(s, 1);
    CHECK(s.items.empty() && s.row == 0);
}

static void testHistory() {
    thermal::History h; int lo, hi;
    CHECK(!h.range(&lo, &hi) && h.add(100, 60) && !h.add(101, 70) && h.add(102, 70) && h.range(&lo, &hi) && lo == 60 && hi == 70);
    CHECK(h.values[299] == 70 && h.values[298] == 60);
    CHECK(h.add(110, 65) && h.values[299] == 65 && h.values[298] == 0 && h.values[295] == 70); // hueco
    CHECK(h.add(112, -1) && h.values[299] == 0 && h.add(99999, 50) && h.values[298] == 0);
    for (int i = 0; i < 1000; i++) h.add(100001 + i * 2, 40 + i % 50);
    CHECK(h.range(&lo, &hi) && lo == 40 && hi == 89);
}

int main() {
    char dir[] = "/tmp/toolsXXXXXX";
    g_root = std::string(mkdtemp(dir)) + "/r";
    testSettings(); testArchive(); testTools(); testStorage(); testHistory();
    fs::remove_all(dir);
    printf("%d comprobaciones, %d fallas\n", g_checks, g_failures);
    return g_failures != 0;
}
