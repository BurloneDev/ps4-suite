// Pestañas Estado, Limpieza y Disco: estado y reglas, sin nada de la consola: se prueba en PC.
#pragma once
#include <stdint.h>
#include <string>
#include "cleaner.h"
#include "disk_bench.h"
#include "input.h"
#include "sys_monitor.h"

namespace perf {

enum Tab { Status, Cleaning, Disk, kTabs }; // la suite elige cual se ve
enum class Tone { Info, Good, Warning, Bad };
enum class Job { None, Scan, Clean, Bench, Ready };

struct ReadyCheck { bool done = false, ok = false; cleaner::Outcome cleaned; };

struct State {
    int tab = Status;
    bool privileged = false;
    monitor::Snapshot system;

    int row = 0;
    bool selected[cleaner::kCategories] = {true, true, true};
    bool scanned = false;
    cleaner::Scan scan;

    bool benchDone = false;
    bench::Result bench;
    ReadyCheck ready;

    std::string message;
    Tone tone = Tone::Info;

    void say(Tone t, const std::string &text) { tone = t; message = text; }
    uint64_t selectedBytes() const;
    int selectedFiles() const;
};

void start(State &s, int privilegeError, bool padOk);
void refresh(State &s);               // lecturas en tiempo real
Job handle(State &s, uint32_t pressed); // que trabajo pide el boton
const char *busyText(Job j);
void run(State &s, Job j, const bench::Progress &progress);

} // namespace perf
