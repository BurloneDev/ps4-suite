#include "perf_state.h"

#include "os.h"

namespace perf {
namespace {

std::string files(int n) { return std::to_string(n) + (n == 1 ? " archivo" : " archivos"); }

void doScan(State &s) {
    s.scan = cleaner::scan();
    s.scanned = true;
    if (s.scan.items.empty())
        s.say(Tone::Good, "No hay nada que limpiar.");
    else
        s.say(Tone::Info, "Escaneo listo. Todavía no se ha borrado nada.");
}

void doClean(State &s) {
    const cleaner::Outcome o = cleaner::clean(s.scan, s.selected);
    s.scan = cleaner::scan();
    refresh(s);
    const std::string freed = "Liberados " + monitor::formatBytes(o.bytes) + " en " + files(o.files) + ".";
    if (o.failed)
        s.say(Tone::Warning, freed + " No se pudieron borrar " + files(o.failed) + ".");
    else
        s.say(Tone::Good, freed);
}

void doBench(State &s, const bench::Progress &progress) {
    const bench::Result r = bench::run(progress);
    refresh(s);
    switch (r.status) {
    case bench::Status::Ok:
        s.bench = r;
        s.benchDone = true;
        s.say(Tone::Good, "Prueba terminada.");
        break;
    case bench::Status::NoSpace:
        s.say(Tone::Bad, "La prueba necesita al menos 1,3 GB libres en el disco.");
        break;
    case bench::Status::UnknownSpace:
        s.say(Tone::Bad, "Sin leer el espacio libre no hago la prueba, para no llenar el disco.");
        break;
    case bench::Status::WriteError:
        s.say(Tone::Bad, "Error al escribir en el disco. La prueba se detuvo.");
        break;
    case bench::Status::ReadError:
        s.say(Tone::Bad, "Error al leer del disco. La prueba se detuvo.");
        break;
    case bench::Status::Cancelled:
        s.say(Tone::Info, "Prueba cancelada.");
        break;
    }
    if (!r.removed)
        s.say(Tone::Bad, "No se pudo borrar " + bench::kPath + ". Usa la pestaña Limpieza.");
    else if (r.status != bench::Status::NoSpace && r.status != bench::Status::UnknownSpace)
        s.message += " El archivo temporal ya se borró.";
}

void doReady(State &s) {
    const bool all[cleaner::kCategories] = {true, true, true};
    s.ready.cleaned = cleaner::clean(cleaner::scan(), all);
    s.scanned = false; // el escaneo de la otra pestaña quedo viejo
    s.scan = cleaner::Scan();
    refresh(s);
    s.ready.done = true;
    s.ready.ok = s.system.diskOk && !s.system.lowDisk();
    if (s.ready.ok)
        s.say(Tone::Good, "Todo en orden. Sal con Círculo y abre tu juego.");
    else if (s.system.diskOk)
        s.say(Tone::Warning, "Queda poco espacio. Borra algún juego o captura que no uses.");
    else
        s.say(Tone::Bad, "No se pudo leer el espacio libre del disco.");
}

} // namespace

uint64_t State::selectedBytes() const {
    uint64_t n = 0;
    for (int i = 0; i < cleaner::kCategories; i++)
        n += selected[i] ? scan.groups[i].bytes : 0;
    return n;
}

int State::selectedFiles() const {
    int n = 0;
    for (int i = 0; i < cleaner::kCategories; i++)
        n += selected[i] ? scan.groups[i].files : 0;
    return n;
}

void refresh(State &s) { s.system = monitor::read(); }

void start(State &s, int privilegeError, bool padOk) {
    s.privileged = privilegeError == 0;
    if (!s.privileged)
        s.say(Tone::Bad, "GoldHEN no dio permisos (error " + std::to_string(privilegeError) +
                             "). Carga GoldHEN y abre la app de nuevo.");
    else if (!padOk)
        s.say(Tone::Bad, "No se pudo abrir el mando.");
    else
        s.say(Tone::Info, "Pulsa X para preparar la consola antes de jugar.");
    os::Info i; // resto de una prueba que se cerro a medias
    if (s.privileged && os::info(bench::kPath, &i) && i.kind == os::Kind::File)
        os::removeFile(bench::kPath);
    refresh(s);
}

Job handle(State &s, uint32_t pressed) {
    if (s.tab == Cleaning) {
        if (pressed & input::Up)
            s.row = (s.row + cleaner::kCategories - 1) % cleaner::kCategories;
        if (pressed & input::Down)
            s.row = (s.row + 1) % cleaner::kCategories;
        if (pressed & input::Square)
            s.selected[s.row] = !s.selected[s.row];
    }
    if (!(pressed & input::Cross) || !s.privileged)
        return Job::None;
    if (s.tab == Status)
        return Job::Ready;
    if (s.tab == Disk)
        return Job::Bench;
    if (!s.scanned || s.scan.items.empty())
        return Job::Scan;
    if (s.selectedFiles() > 0)
        return Job::Clean;
    s.say(Tone::Info, "No hay archivos en lo que tienes marcado.");
    return Job::None;
}

const char *busyText(Job j) {
    switch (j) {
    case Job::Scan: return "Escaneando…";
    case Job::Clean: return "Limpiando…";
    case Job::Bench: return "Preparando la prueba…";
    case Job::Ready: return "Preparando la consola…";
    default: return "";
    }
}

void run(State &s, Job j, const bench::Progress &progress) {
    if (j == Job::Scan)
        doScan(s);
    else if (j == Job::Clean)
        doClean(s);
    else if (j == Job::Bench)
        doBench(s, progress);
    else if (j == Job::Ready)
        doReady(s);
}

} // namespace perf
