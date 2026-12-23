// Pruebas de PC de toda la logica, sobre un disco de PS4 simulado.
#include <filesystem>
#include <fstream>
#include <map>
#include <set>
#include <stdio.h>
#include <stdlib.h>
#include "perf_state.h"
#include "os.h"

namespace fs = std::filesystem;
extern std::string g_root;
extern os::Space g_space;
extern std::map<std::string, uint64_t> g_sysctl;
namespace os { extern uint64_t g_freePages, g_appTotal, g_appFree; }
extern int g_failWriteAfter;
extern bool g_failRemove;
static int g_failures = 0, g_checks = 0;
#define CHECK(x) do { g_checks++; if (!(x)) { g_failures++; printf("FALLA %s:%d: %s\n", __FILE__, __LINE__, #x); } } while (0)

static void put(const std::string &path, size_t size, int ageHours = 72) {
    const fs::path p = g_root + path;
    fs::create_directories(p.parent_path());
    std::ofstream(p, std::ios::binary) << std::string(size, 'x');
    fs::last_write_time(p, fs::file_time_type::clock::now() - std::chrono::hours(ageHours));
}
static bool has(const std::string &path) { return fs::exists(fs::symlink_status(g_root + path)); }
static std::set<std::string> allFiles() {
    std::set<std::string> s;
    for (auto &e : fs::recursive_directory_iterator(g_root))
        if (!e.is_directory()) s.insert(e.path().string().substr(g_root.size()));
    return s;
}
static void fresh() {
    g_failRemove = false; g_failWriteAfter = -1;
    g_space = {100ull << 30, 60ull << 30, 40ull << 30};
    fs::remove_all(g_root); fs::create_directories(g_root + "/user"); fs::create_directories(g_root + "/data");
}

static const char *const kJunk[] = {
    "/data/sce_coredumps/CUSA00001_1/CUSA00001_1.sorbisdmp", "/data/sce_coredumps/CUSA00001_1/CUSA00001_1.orbisdmpmanifest",
    "/data/sce_coredumps/CUSA00001_1/report.log", "/data/sce_coredumps/CUSA00001_1/orbiscore-systemcrash.orbisstate",
    "/data/sce_coredumps/CUSA00001_1/playgo-status.xml", "/data/orbiscore-14-0x3c-eboot.bin.orbisdmp",
    "/data/GoldHEN/klog.log", "/data/GoldHEN/plugins/game_patch.LOG", "/data/GoldHEN/klog.log.2",
    "/user/system/webkit/webbrowser/cache/a1", "/user/system/webkit/secure/Cache/x/b2", "/user/temp_bench.bin",
};
static const char *const kKeep[] = {
    "/data/GoldHEN/plugins.ini", "/data/GoldHEN/config.ini", "/data/GoldHEN/plugins/game_patch.prx",
    "/data/GoldHEN/patches/xml/CUSA08966.xml", "/data/GoldHEN/patches/settings/0x1.txt", "/data/GoldHEN/cheats/json/a.json",
    "/data/GoldHEN/plugins.ini.bak", "/data/GoldHEN/log.dat", "/data/GoldHEN/x.log.ini", "/data/GoldHEN/12",
    "/data/other/app.log", "/data/app.log", "/data/save.orbisdmp", "/data/sce_coredumps/CUSA2/photo.png",
    "/user/home/10000000/savedata/CUSA00001/sdimg_a", "/user/home/10000000/savedata/cache/a.log",
    "/user/app/CUSA00001/app.pkg", "/user/patch/CUSA00001/patch.pkg", "/user/addcont/CUSA1/ac.pkg",
    "/user/system/webkit/webbrowser/appcache/ApplicationCache.db", "/user/system/webkit/secure/appcache/cache/x",
    "/user/system/webkit/webbrowser/cookies.dat", "/user/system/webkit/webbrowser/cache/ApplicationCache.db",
    "/user/system/webkit/webbrowser/localstorage/cache/a", "/system_data/priv/mms/app.db", "/system_data/cache/a",
    "/data/GoldHEN/savedata/a.log", "/user/temp_bench.bin2",
};

static void testCleaner() {
    fresh();
    for (auto p : kJunk) put(p, 1000);
    for (auto p : kKeep) put(p, 1000);
    put("/data/sce_coredumps/CUSA3_1/new.sorbisdmp", 5, 1);
    put("/data/GoldHEN/today.log", 5, 2);
    put("/data/GoldHEN/future.log", 5, -500); // reloj de la consola atrasado
    fs::create_symlink(g_root + "/user/home/10000000/savedata", g_root + "/data/GoldHEN/link");
    fs::create_symlink(g_root + "/user/app/CUSA00001/app.pkg", g_root + "/data/GoldHEN/link.log");
    fs::create_directories(g_root + "/data/GoldHEN/folder.log");

    const auto before = allFiles();
    const cleaner::Scan s = cleaner::scan();
    CHECK(allFiles() == before); // escanear no borra
    CHECK(s.items.size() == std::size(kJunk));
    CHECK(s.groups[cleaner::Dumps].files == 6 && s.groups[cleaner::Dumps].recent == 1);
    CHECK(s.groups[cleaner::BrowserCache].files == 3 && s.groups[cleaner::BrowserCache].bytes == 3000);
    CHECK(s.groups[cleaner::GoldhenLogs].files == 3 && s.groups[cleaner::GoldhenLogs].recent == 2);

    const bool onlyLogs[] = {false, false, true}, all[] = {true, true, true};
    cleaner::Outcome o = cleaner::clean(s, onlyLogs);
    CHECK(o.files == 3 && o.bytes == 3000 && o.failed == 0 && has(kJunk[0]));
    o = cleaner::clean(cleaner::scan(), all);
    CHECK(o.files == 9 && o.failed == 0);
    auto expected = before;
    for (auto p : kJunk) expected.erase(p);
    CHECK(allFiles() == expected); // exactamente la basura y nada mas
    CHECK(!has("/data/sce_coredumps/CUSA00001_1") && has("/data/sce_coredumps/CUSA2") && has("/data/GoldHEN/folder.log"));

    // Rutas falsas metidas a mano en la lista tampoco se borran.
    cleaner::Scan forged;
    for (auto p : kKeep) for (int c = 0; c < cleaner::kCategories; c++) forged.items.push_back({p, 1, cleaner::Category(c)});
    forged.items.push_back({"/data/GoldHEN/../GoldHEN/today.log", 1, cleaner::GoldhenLogs});
    forged.items.push_back({"/data/GoldHEN/today.log", 1, cleaner::GoldhenLogs});
    forged.items.push_back({"/data/GoldHEN/link.log", 1, cleaner::GoldhenLogs});
    o = cleaner::clean(forged, all);
    CHECK(o.files == 0 && allFiles() == expected);

    put(kJunk[6], 10);
    g_failRemove = true;
    o = cleaner::clean(cleaner::scan(), all);
    CHECK(o.failed == 1 && o.files == 0 && o.bytes == 0);

    fresh(); fs::remove_all(g_root + "/data");
    CHECK(cleaner::scan().items.empty());
}

static void testBench() {
    fresh();
    int last = -1;
    bench::Result r = bench::run([&](int p, const char *) { CHECK(p >= last && p <= 100); last = p; return true; });
    CHECK(r.status == bench::Status::Ok && r.writeMBs > 0 && r.readMBs > 0 && r.accessMs > 0 && r.removed);
    CHECK(!has(bench::kPath));
    for (int stopAt : {0, 60, 90}) {
        r = bench::run([&](int p, const char *) { return p < stopAt; });
        CHECK(r.status == bench::Status::Cancelled && r.removed && !has(bench::kPath));
    }
    g_failWriteAfter = 5; // disco lleno a medias
    r = bench::run([](int, const char *) { return true; });
    CHECK(r.status == bench::Status::WriteError && r.removed && !has(bench::kPath));
    fresh();
    g_space.available = 1200ull << 20;
    r = bench::run([](int, const char *) { return true; });
    CHECK(r.status == bench::Status::NoSpace && !has(bench::kPath));

    g_space = {0, 0, 0};
    CHECK(bench::run([](int, const char *) { return true; }).status == bench::Status::UnknownSpace && !has(bench::kPath));

    auto d = [](double w, double rd, double ms) { return bench::diagnose({bench::Status::Ok, w, rd, ms, true}).title; };
    CHECK(d(90, 95, 8) == "HDD estándar" && d(30, 40, 14) == "HDD lento" && d(250, 400, 0.2) == "SSD óptimo");
    CHECK(d(40, 90, 0.3) == "SSD lento" && d(90, 3000, 0.01) == "Resultado no concluyente");
}

static void testMonitor() {
    fresh();
    g_sysctl = {{"hw.physmem", 8ull << 30}, {"vm.stats.vm.v_free_count", 65536}, {"hw.pagesize", 16384}};
    monitor::Snapshot m = monitor::read();
    CHECK(m.diskOk && m.diskFreePercent() == 40 && !m.lowDisk());
    CHECK(m.memoryOk && m.memFree == 1ull << 30 && m.memUsed() == 7ull << 30);
    g_space = {1000, 850, 150}; CHECK(!monitor::read().lowDisk());
    g_space = {1000, 851, 149}; CHECK(monitor::read().lowDisk());
    g_space = {0, 0, 0}; CHECK(!monitor::read().diskOk && !monitor::read().lowDisk());
    g_sysctl["vm.stats.vm.v_free_count"] = 1ull << 30; CHECK(!monitor::read().memoryOk); // lectura absurda
    // Sin vm.stats se usa vmtotal, y sin hw.pagesize, paginas de 16 KB.
    g_sysctl = {{"hw.physmem", 8ull << 30}}; os::g_freePages = 131072;
    m = monitor::read(); CHECK(m.memoryOk && !m.memoryIsAppPool && m.memFree == 2ull << 30);
    g_sysctl.clear(); os::g_freePages = 0;
    m = monitor::read(); CHECK(!m.memoryOk && m.memoryError == "Código 2 / 2");
    os::g_appTotal = 5ull << 30; os::g_appFree = 4ull << 30;
    m = monitor::read(); CHECK(m.memoryOk && m.memoryIsAppPool && m.memUsed() == 1ull << 30);
    os::g_appTotal = 0;
    CHECK(monitor::formatBytes(0) == "0 MB" && monitor::formatBytes(5) == "< 0,1 MB");
    CHECK(monitor::formatBytes(1536ull << 20) == "1,5 GB" && monitor::formatBytes(300 << 20) == "300,0 MB");
    CHECK(monitor::formatUptime(3661) == "01:01:01" && monitor::formatUptime(90061) == "1 d 01:01:01");
}

static void testApp() {
    using namespace perf;
    fresh();
    auto quiet = [](int, const char *) { return true; };
    put("/user/temp_bench.bin", 100, 0);
    put("/data/GoldHEN/a.log", 2000);
    State s;
    start(s, 0, true);
    CHECK(!has("/user/temp_bench.bin"));

    input::Input in; // un boton mantenido actua una vez; lo pulsado al abrir se ignora
    CHECK(in.update(input::Cross) == 0 && in.update(0) == 0 && in.update(input::Cross) == input::Cross && in.update(input::Cross) == 0);

    s.tab = Cleaning;
    CHECK(handle(s, input::Cross) == Job::Scan);
    run(s, Job::Scan, quiet);
    CHECK(has("/data/GoldHEN/a.log") && s.selectedFiles() == 1);
    handle(s, input::Up); CHECK(s.row == cleaner::GoldhenLogs);
    handle(s, input::Square); CHECK(s.selectedFiles() == 0 && handle(s, input::Cross) == Job::None);
    handle(s, input::Square); CHECK(handle(s, input::Cross) == Job::Clean);
    run(s, Job::Clean, quiet);
    CHECK(!has("/data/GoldHEN/a.log") && s.tone == Tone::Good && handle(s, input::Cross) == Job::Scan);

    s.tab = Disk; CHECK(handle(s, input::Cross) == Job::Bench);
    s.tab = Status; CHECK(handle(s, input::Cross) == Job::Ready);
    put("/data/GoldHEN/b.log", 10);
    run(s, Job::Ready, quiet);
    CHECK(s.ready.done && s.ready.ok && s.ready.cleaned.files == 1 && !has("/data/GoldHEN/b.log"));
    g_space = {1000, 900, 100};
    run(s, Job::Ready, quiet); CHECK(!s.ready.ok && s.tone == Tone::Warning);
    g_space = {0, 0, 0};
    run(s, Job::Ready, quiet); CHECK(!s.ready.ok && s.tone == Tone::Bad);

    State denied; // sin permisos no se ejecuta nada
    start(denied, -78, true);
    for (int t = 0; t < kTabs; t++) { denied.tab = t; CHECK(handle(denied, input::Cross) == Job::None); }
}

int main() {
    char dir[] = "/tmp/perfboostXXXXXX";
    g_root = mkdtemp(dir);
    testCleaner(); testBench(); testMonitor(); testApp();
    fs::remove_all(g_root);
    printf("%d comprobaciones, %d fallas\n", g_checks, g_failures);
    return g_failures != 0;
}
