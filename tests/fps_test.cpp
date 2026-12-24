// Pruebas de PC de toda la logica, sobre un disco de PS4 simulado.
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <functional>
#include <stdio.h>
#include <stdlib.h>
#include "fps_state.h"
#include "files.h"
#include "patch_bundle.h"
#include "sfo_parser.h"

namespace fs = std::filesystem;
extern std::string g_root;
extern bool g_failWrites;
static int g_failures = 0, g_checks = 0;
#define CHECK(x) do { g_checks++; if (!(x)) { g_failures++; printf("FALLA %s:%d: %s\n", __FILE__, __LINE__, #x); } } while (0)

static std::string le(uint32_t v, int n) { std::string s; while (n--) { s += char(v); v >>= 8; } return s; }
static std::string be(uint32_t v) { std::string s; for (int i = 24; i >= 0; i -= 8) s += char(v >> i); return s; }

static std::string makeSfo(const std::string &id, const std::string &title, const std::string &ver) {
    const std::pair<std::string, std::string> kv[] = {{"APP_VER", ver}, {"TITLE", title}, {"TITLE_ID", id}};
    std::string keys, values, index;
    for (auto &[k, v] : kv) {
        index += le(keys.size(), 2) + le(0x204, 2) + le(v.size() + 1, 4) + le(v.size() + 5, 4) + le(values.size(), 4);
        keys += k + '\0';
        values += v + std::string(5, '\0');
    }
    return std::string("\0PSF", 4) + le(0x101, 4) + le(20 + index.size(), 4) +
           le(20 + index.size() + keys.size(), 4) + le(3, 4) + index + keys + values;
}
static std::string makePkg(const std::string &sfo) {
    std::string p = "\x7F" "CNT";
    p.resize(0x10); p += be(2); p += be(0); p += be(0x40); p.resize(0x40);
    p += be(0x10) + be(0) + be(0) + be(0) + be(0) + be(0) + std::string(8, '\0');
    p += be(0x1000) + be(0) + be(0) + be(0) + be(0x100) + be(sfo.size()) + std::string(8, '\0');
    p.resize(0x100);
    return p + sfo;
}
static void put(const std::string &path, const std::string &data) {
    fs::create_directories(fs::path(g_root + path).parent_path());
    std::ofstream(g_root + path, std::ios::binary) << data;
}
static std::string get(const std::string &path) { std::string s; files::read(path, &s); return s; }
static void freshDisk() { g_failWrites = false; fs::remove_all(g_root); fs::create_directories(g_root + "/data"); }

static const char kXml[] = R"x(<?xml version="1.0" encoding="utf-8"?>
<!-- <Metadata Name="trampa"> -->
<Patch>
    <TitleID>
        <ID>CUSA00900</ID>
        <ID>CUSA00207</ID>
    </TitleID>
    <Metadata Title="Bloodborne"
              Name="Skip Logos"
              Note="a > b"
              Author="x"
              PatchVer="1.0"
              AppVer="01.09"
              AppElf="eboot.bin">
        <PatchList><Line Type="byte" Address="0x1" Value="0x2"/></PatchList>
    </Metadata>
    <Metadata Title="Bloodborne" Name="60 FPS (With Deltatime)" isEnabled="false" AppVer="01.09" AppElf="eboot.bin"><PatchList/></Metadata>
    <Metadata Title="Bloodborne" Name="30 FPS Fix" AppVer="mask" AppElf="eboot.bin"><PatchList/></Metadata>
    <Metadata Title="Bloodborne" Name="60 FPS" AppVer="01.00" AppElf="eboot.bin"><PatchList/></Metadata>
</Patch>
)x";
static const std::string kIniOn = "[settings]\nshow_load_notification=true\n\n[default]\n/data/GoldHEN/plugins/game_patch.prx\n";

static void testSfo() {
    sfo::Info i;
    const std::string good = makeSfo("CUSA00900", "Bloodborne™", "01.09");
    CHECK(sfo::parse(good, &i) && i.titleId == "CUSA00900" && i.title == "Bloodborne™" && i.version == "01.09");
    for (size_t n = 0; n < good.size(); n++) sfo::parse(good.substr(0, n), &i);   // no debe salirse
    for (size_t n = 0; n < good.size(); n++) { std::string b = good; b[n] = char(0xFF); sfo::parse(b, &i); }
    CHECK(!sfo::parse("", &i));
    freshDisk();
    put("/a.pkg", makePkg(good)); put("/b.pkg", "basura");
    CHECK(sfo::readFromPkg("/a.pkg", &i) && i.version == "01.09");
    CHECK(!sfo::readFromPkg("/b.pkg", &i) && !sfo::readFromPkg("/no", &i));
}

static void testNames() {
    using namespace patches;
    CHECK(fpsOf("60 FPS (For Base Console)") == 60 && fpsOf("Unlock FPS") == 60);
    CHECK(fpsOf("Remove 30FPS Cap") == 60 && fpsOf("30 FPS Fix (Proper Frame Pacing)") == 30);
    CHECK(fpsOf("Display Framerate Stats") == 0 && fpsOf("Resolution Patch (720p)") == 0);
    CHECK(fpsOf("Unlock FPS 120fps") == 120 && fpsOf("60/120 FPS") == 120 && fpsOf("Resolution Patch (1200p)") == 0);
    CHECK(isHighlighted("Resolution Patch") && isHighlighted("Display Framerate Stats") && !isHighlighted("Skip Logos"));
    CHECK(versionMatches("01.09", "01.09") && versionMatches("mask", "01.02") && !versionMatches("01.09", "01.00"));
    CHECK(isTitleId("CUSA00900") && !isTitleId("Bloodborne") && !isTitleId("cusa00900"));
}

static void testXml() {
    using namespace patches;
    std::vector<Patch> l; std::vector<std::string> ids; std::string m;
    CHECK(parse(kXml, xmlPath("CUSA00900"), &l, &ids) && l.size() == 4 && ids.size() == 2);
    CHECK(markEnabled(kXml, {true, true, false, false}, &m));
    std::vector<Patch> l2;
    CHECK(parse(m, xmlPath("CUSA00900"), &l2) && l2.size() == 4);
    for (size_t i = 0; i < l2.size(); i++) CHECK(l[i].hash == l2[i].hash);
    CHECK(m.find("<Metadata isEnabled=\"true\" Title=\"Bloodborne\"\n") != std::string::npos);
    CHECK(m.find("Name=\"60 FPS (With Deltatime)\" isEnabled=\"true\"") != std::string::npos);
    CHECK(m.find("<Metadata Name=\"trampa\">") != std::string::npos);
    std::string again; CHECK(markEnabled(m, {true, true, false, false}, &again) && again == m);
    CHECK(!markEnabled(kXml, {true}, &m) && !parse("<Patch><Metadata", "", &l) && !parse("", "", &l));
}

static void testIni() {
    using namespace patches;
    CHECK(pluginActive(kIniOn, kGamePatch) && !pluginActive(kIniOn, kFliprateRemover));
    const std::string off = setPluginActive(kIniOn, kGamePatch, false);
    CHECK(off.find("\n;/data/GoldHEN/plugins/game_patch.prx\n") != std::string::npos && !pluginActive(off, kGamePatch));
    CHECK(setPluginActive(off, kGamePatch, true) == kIniOn);
    for (const char *s : {"", "[settings]\nx=1", "[default]", "[default]\n", "[default]\r\n/data/GoldHEN/plugins/game_patch.prx=false\r\n",
                          "[CUSA00900]\n/data/GoldHEN/plugins/game_patch.prx\n"}) {
        CHECK(!pluginActive(s, kGamePatch));
        const std::string on = setPluginActive(s, kGamePatch, true);
        CHECK(pluginActive(on, kGamePatch));
        CHECK(!pluginActive(setPluginActive(on, kGamePatch, false), kGamePatch));
    }
    CHECK(setPluginActive("[CUSA00900]\n/data/GoldHEN/plugins/x.prx\n", kGamePatch, true).find("[CUSA00900]\n/data/GoldHEN/plugins/x.prx\n") == 0);
}

static void installGames() {
    freshDisk();
    put("/user/app/CUSA00900/app.pkg", makePkg(makeSfo("CUSA00900", "Bloodborne", "01.00")));
    put("/user/patch/CUSA00900/patch.pkg", makePkg(makeSfo("CUSA00900", "Bloodborne", "01.09")));
    put("/user/app/CUSA00207/app.pkg", makePkg(makeSfo("CUSA00207", "Bloodborne EU", "01.05")));
    put("/user/app/CUSA11111/app.pkg", makePkg(makeSfo("CUSA11111", "Otro", "01.00")));
    put("/user/app/THRM00001/app.pkg", makePkg(makeSfo("THRM00001", "Homebrew", "01.00")));
    put("/mnt/ext0/user/app/CUSA22222/app.pkg", makePkg(makeSfo("CUSA22222", "Externo", "01.00")));
    put("/data/GoldHEN/patches/xml/CUSA00900.xml", kXml);
}

static void testFlow() {
    installGames();
    fps::State s; fps::start(s);
    CHECK(s.games.size() == 4 && s.games[0].id == "CUSA00900" && s.games[0].version == "01.09");
    CHECK(s.games[0].patches.size() == 3 && s.games[0].patches[0].fps && s.games[0].patches[2].name == "Skip Logos");

    // Perfiles: exclusivos entre si y sin tocar los demas parches.
    fps::handle(s, input::R2); CHECK(fps::currentProfile(s.games[0]) == 60);
    int on = 0; for (auto &p : s.games[0].patches) on += p.enabled;
    CHECK(on == 1);
    const auto &sixty = *std::find_if(s.games[0].patches.begin(), s.games[0].patches.end(), [](auto &p) { return p.fps == 60; });
    char path[64]; snprintf(path, sizeof path, "/data/GoldHEN/patches/settings/0x%016lx.txt", (unsigned long)sixty.hash);
    CHECK(get(path) == "1\n");
    CHECK(get("/data/GoldHEN/patches/xml/CUSA00900.xml").find("isEnabled=\"true\"") != std::string::npos);
    fps::State again; fps::start(again); CHECK(fps::currentProfile(again.games[0]) == 60);
    fps::handle(s, input::R2); CHECK(fps::currentProfile(s.games[0]) == 0 && get(path) == "0\n");

    // Parche suelto y navegacion.
    fps::handle(s, input::Cross); CHECK(s.inPatches);
    fps::handle(s, input::Up); CHECK(s.patch == 2);
    fps::handle(s, input::Cross); CHECK(s.games[0].patches[2].enabled);
    CHECK(fps::handle(s, input::Circle) && !s.inPatches);
    CHECK(!fps::handle(s, input::Circle));

    // Un fallo de disco no cambia nada ni se anuncia como exito.
    g_failWrites = true; fps::handle(s, input::R2);
    CHECK(fps::currentProfile(s.games[0]) == 0 && s.kind == fps::MessageKind::Bad);
    g_failWrites = false;

    // Plugins: sin el .prx no se enciende; con el, queda copia .bak.
    fs::remove(g_root + "/data/GoldHEN/plugins/game_patch.prx"); fps::rescan(s);
    fps::handle(s, input::Square); CHECK(!s.gamePatch.active && !files::exists(patches::kPluginsIni));
    put("/data/GoldHEN/plugins.ini", "[default]\n");
    put("/data/GoldHEN/plugins/game_patch.prx", "x");
    fps::rescan(s); fps::handle(s, input::Square);
    CHECK(s.gamePatch.active && get("/data/GoldHEN/plugins.ini.bak") == "[default]\n");
}

static void test120() {
    installGames();
    std::string x = kXml; x.replace(x.find("Skip Logos"), 10, "120 FPS");
    put("/data/GoldHEN/patches/xml/CUSA00900.xml", x);
    fps::State s; fps::start(s);
    fps::handle(s, input::Cross);
    while (s.games[0].patches[s.patch].fps != 120) fps::handle(s, input::Down);
    fps::handle(s, input::Cross); CHECK(fps::currentProfile(s.games[0]) == 120);
    fps::handle(s, input::R2); CHECK(fps::currentProfile(s.games[0]) == 60);
    int on = 0; for (auto &p : s.games[0].patches) on += p.enabled;
    CHECK(on == 1);
}

static void testUsb() {
    installGames();
    fs::remove(g_root + "/data/GoldHEN/patches/xml/CUSA00900.xml");
    fps::State s; fps::start(s);
    put("/mnt/usb0/Bloodborne-Orbis.xml", kXml);
    put("/mnt/usb0/roto.xml", "<Patch>");
    put("/mnt/usb0/._Bloodborne-Orbis.xml", "mac");
    put("/mnt/usb0/game_patch.prx", "\x7F" "ELF" + std::string(100, 'a'));
    put("/mnt/usb0/falso.prx", std::string(100, 'a'));
    auto r = patches::importFrom("/mnt/usb0");
    CHECK(r.usbFound && r.xml == 2 && r.prx == 1 && r.failed == 2);
    CHECK(files::exists("/data/GoldHEN/patches/xml/CUSA00900.xml") && files::exists("/data/GoldHEN/patches/xml/CUSA00207.xml"));
    fps::rescan(s); CHECK(s.games[0].patches.size() == 3);
    while (fps::currentProfile(s.games[0]) != 60) fps::handle(s, input::R2);
    fps::rescan(s);  // reimportar conserva lo activado y no reescribe
    CHECK(fps::currentProfile(s.games[0]) == 60);
    r = patches::importFrom("/mnt/usb0"); CHECK(r.xml == 0 && r.prx == 0 && r.unchanged == 3);
    CHECK(!patches::importFrom("/mnt/usb1").usbFound);
}

static void testBundle() {
    const std::string xml = "/data/GoldHEN/patches/xml/CUSA08966.xml";
    freshDisk();
    put("/user/app/CUSA08966/app.pkg", makePkg(makeSfo("CUSA08966", "Days Gone", "01.81")));
    fps::State s; fps::start(s);  // consola sin ningun XML
    CHECK(fps::profileAvailable(s.games[0], 60) && files::exists(xml));
    fps::handle(s, input::R2); CHECK(fps::currentProfile(s.games[0]) == 60);
    std::string old = get(xml);
    fps::rescan(s); CHECK(fps::currentProfile(s.games[0]) == 60 && get(xml) == old);

    // Los plugins que faltan se instalan apagados; los existentes no se tocan.
    CHECK(s.gamePatch.installed && !s.gamePatch.active && s.fliprate.installed);
    std::ifstream a("assets/game_patch.prx", std::ios::binary), b("assets/fliprate_remover.prx", std::ios::binary);
    CHECK(get("/data/GoldHEN/plugins/game_patch.prx") == std::string(std::istreambuf_iterator<char>(a), {}));
    CHECK(get("/data/GoldHEN/plugins/fliprate_remover.prx") == std::string(std::istreambuf_iterator<char>(b), {}));
    put("/data/GoldHEN/plugins/game_patch.prx", "propio"); fps::State s2; fps::start(s2);
    CHECK(get("/data/GoldHEN/plugins/game_patch.prx") == "propio");

    // Un XML viejo sin parche para esta version se reemplaza, con copia.
    std::string stale = kXml;
    put(xml, stale); fps::rescan(s);
    CHECK(get(xml + ".bak") == "" && s.games[0].patches.size() == 1); // "mask" vale: se respeta
    stale.replace(stale.find("\"mask\""), 6, "\"01.00\"");
    put(xml, stale); fps::rescan(s);
    CHECK(get(xml + ".bak") == stale && fps::currentProfile(s.games[0]) == 60);

    // Otra version del juego: lo explica y no ofrece 60 FPS.
    freshDisk();
    put("/user/app/CUSA08966/app.pkg", makePkg(makeSfo("CUSA08966", "Days Gone", "01.00")));
    fps::start(s);
    CHECK(s.games[0].patches.empty() && s.games[0].otherVersions == "01.81");
}

// App compilada sin la base: lo avisa, y el patch1.zip oficial
// descomprimido en el USB (patches/xml) la completa.
static void testNoBundle() {
    freshDisk();
    put("/user/app/CUSA00900/app.pkg", makePkg(makeSfo("CUSA00900", "Bloodborne", "01.09")));
    fps::State s; fps::start(s);
    CHECK(s.noDatabase && s.kind == fps::MessageKind::Bad && s.games.size() == 1 && s.games[0].patches.empty());
    CHECK(s.gamePatch.installed && s.fliprate.installed); // los plugins si van incluidos
    fps::rescan(s); CHECK(s.noDatabase);                  // sin USB sigue el aviso
    put("/mnt/usb0/patches/xml/CUSA00900.xml", kXml);
    fps::rescan(s); CHECK(!s.noDatabase && fps::profileAvailable(s.games[0], 60));
    fps::handle(s, input::R2); CHECK(fps::currentProfile(s.games[0]) == 60);
}

static void testInput() {
    input::Input in;
    CHECK(in.update(input::Cross) == 0 && in.update(0) == 0 && in.update(input::Cross) == input::Cross && in.update(input::Cross) == 0);
    in.update(0); int n = 0; for (int i = 0; i < 60; i++) n += in.update(input::Down) != 0;
    CHECK(n > 3 && n < 10);
}

int main() {
    char dir[] = "/tmp/ps4discoXXXXXX";
    if (!mkdtemp(dir)) return 1;
    g_root = std::string(dir) + "/r";
    testSfo(); testNames(); testXml(); testIni(); testFlow(); test120(); testUsb();
    if (bundle::hasPatches()) testBundle(); else testNoBundle();
    testInput();
    fs::remove_all(dir);
    printf("%d comprobaciones, %d fallas\n", g_checks, g_failures);
    return g_failures != 0;
}
