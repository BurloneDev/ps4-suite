#include "tools_state.h"

#include "backup.h"
#include "files.h"

namespace tools {
namespace {

void say(State &s, Tone tone, const std::string &text) {
    s.tone = tone;
    s.message = text;
}

void store(State &s, const std::string &done) {
    if (settings::save(s.settings))
        say(s, Tone::Good, done);
    else
        say(s, Tone::Bad, "No se pudo guardar el ajuste en /data/ps4suite.");
}

std::string patchCount(int n) {
    return n == 1 ? "1 parche cambió" : std::to_string(n) + " parches cambiaron";
}

// El umbral que esta puesto ahora, aunque se haya elegido con otra app.
settings::Data current(const State &s, const thermal::State &t) {
    settings::Data d = s.settings;
    if (t.applied >= fan::kMinTarget && t.applied <= fan::kMaxTarget)
        d.target = t.applied;
    return d;
}

bool keepForUndo(const State &s, const thermal::State &t) {
    return files::makeDir(settings::kFolder) &&
           files::writeAtomic(backup::kUndoFile, backup::pack(backup::collect(current(s, t), false)));
}

void save(State &s, const thermal::State &t) {
    if (s.info.usb.empty()) {
        say(s, Tone::Bad, "Conecta un USB en formato FAT32 o exFAT y prueba de nuevo.");
        return;
    }
    const backup::Archive a = backup::collect(current(s, t), true);
    const std::string &root = s.info.usb[0].root;
    if (files::makeDir(root + backup::kUsbFolder) &&
        files::writeExternal(root + backup::kUsbName, backup::pack(a)))
        say(s, Tone::Good, "Respaldo guardado y comprobado en el USB. Parches activos: " +
                               std::to_string(a.enabled.size()) + ".");
    else
        say(s, Tone::Bad, "No se pudo escribir en el USB. ¿Tiene espacio y está en FAT32 o exFAT?");
    refresh(s);
}

// Aplica un respaldo entero: ajustes, umbral, plugins y parches.
void applyArchive(State &s, thermal::State &t, fan::Controller &fc, const backup::Archive &a,
                  const std::string &done) {
    int changed = 0;
    const bool files = backup::apply(a, &changed);
    s.settings = a.settings;
    const bool saved = settings::save(s.settings);
    const bool target = !a.settings.target || t.applied == a.settings.target ||
                        thermal::applyTarget(t, fc, a.settings.target, "Umbral restaurado: %d °C");
    if (files && saved && target)
        say(s, Tone::Good, done + " " + patchCount(changed) + ".");
    else if (!target)
        say(s, Tone::Bad, "No se pudo cambiar el umbral del ventilador. " + patchCount(changed) + ".");
    else
        say(s, Tone::Bad, "Quedó a medias: no se pudo escribir algún archivo en /data.");
}

void restore(State &s, thermal::State &t, fan::Controller &fc) {
    std::string data;
    backup::Archive a;
    for (const Usb &u : s.info.usb) {
        if (!u.hasBackup)
            continue;
        if (!files::read(u.root + backup::kUsbName, &data) || !backup::unpack(data, &a)) {
            say(s, Tone::Bad, "El respaldo del USB está dañado. No se cambió nada.");
            return;
        }
        if (!keepForUndo(s, t)) {
            say(s, Tone::Bad, "No se pudo guardar el estado actual. No se cambió nada.");
            return;
        }
        s.canUndo = true;
        applyArchive(s, t, fc, a, "Respaldo restaurado.");
        return;
    }
    say(s, Tone::Bad, "No hay ningún respaldo en el USB.");
}

void reset(State &s, thermal::State &t, fan::Controller &fc) {
    if (!keepForUndo(s, t)) {
        say(s, Tone::Bad, "No se pudo guardar el estado actual. No se cambió nada.");
        return;
    }
    s.canUndo = true;
    int changed = 0;
    const bool patched = backup::setPatches({}, &changed);
    const bool target = thermal::applyTarget(t, fc, thermal::kFactoryTarget, "Valor de fábrica restaurado: %d °C");
    if (target)
        s.settings.target = thermal::kFactoryTarget;
    const bool saved = settings::save(s.settings);
    if (patched && target && saved)
        say(s, Tone::Good, "Ventilador en 79 °C y todos los juegos en Original. " + patchCount(changed) + ".");
    else if (!target)
        say(s, Tone::Bad, "Los juegos se cambiaron, pero el ventilador no respondió.");
    else
        say(s, Tone::Bad, "Quedó a medias: no se pudo escribir algún archivo en /data.");
}

void undo(State &s, thermal::State &t, fan::Controller &fc) {
    std::string data;
    backup::Archive a;
    if (!files::read(backup::kUndoFile, &data) || !backup::unpack(data, &a)) {
        say(s, Tone::Bad, "No se pudo leer el estado anterior. No se cambió nada.");
        return;
    }
    applyArchive(s, t, fc, a, "Volviste a como estaba antes.");
}

} // namespace

void start(State &s, bool writable) {
    s.writable = writable;
    s.settings = settings::load();
    s.canUndo = files::exists(backup::kUndoFile);
    s.info.model = os::modelName();
    s.info.firmware = os::firmware();
}

bool refresh(State &s) {
    const std::string ip = os::localIp();
    std::vector<Usb> usb;
    for (const char *root : {"/mnt/usb0", "/mnt/usb1"}) {
        Usb u = {root, {}, false};
        if (!os::mountSpace(root, &u.space))
            continue;
        u.hasBackup = files::exists(u.root + backup::kUsbName);
        usb.push_back(u);
    }
    const bool changed = ip != s.info.ip || !(usb == s.info.usb);
    s.info.ip = ip;
    s.info.usb = usb;
    return changed;
}

void remember(State &s, int target) {
    if (s.settings.target == target)
        return;
    s.settings.target = target;
    settings::save(s.settings);
}

bool handle(State &s, uint32_t pressed) {
    if (pressed & input::Up)
        s.row = (s.row + kRows - 1) % kRows;
    if (pressed & input::Down)
        s.row = (s.row + 1) % kRows;
    const int side = pressed & (input::Right | input::Cross) ? 1 : pressed & input::Left ? -1 : 0;
    if (!side)
        return false;
    if (!s.writable) {
        say(s, Tone::Bad, "Hacen falta los permisos de GoldHEN.");
        return false;
    }
    if (s.row == Remember) {
        s.settings.remember = !s.settings.remember;
        store(s, s.settings.remember ? "La suite aplicará el último umbral al abrirla."
                                     : "La suite no cambiará el umbral al abrirla.");
        return false;
    }
    if (s.row == Alert) {
        s.settings.alert = settings::nextAlert(s.settings.alert, side);
        store(s, s.settings.alert ? "Alerta a los " + std::to_string(s.settings.alert) + " °C, con la suite abierta."
                                  : std::string("Alerta apagada."));
        return false;
    }
    if (!(pressed & input::Cross))
        return false;
    if (s.row == Undo && !s.canUndo) {
        say(s, Tone::Info, "Todavía no hay nada que deshacer.");
        return false;
    }
    return true;
}

const char *busyText(const State &s) {
    switch (s.row) {
    case Save: return "Guardando en el USB…";
    case Restore: return "Restaurando…";
    case Reset: return "Volviendo a Original…";
    default: return "Deshaciendo…";
    }
}

bool run(State &s, thermal::State &t, fan::Controller &fc) {
    refresh(s); // el USB pudo cambiar en el ultimo segundo
    if (s.row == Save) {
        save(s, t);
        return false;
    }
    if (s.row == Restore)
        restore(s, t, fc);
    else if (s.row == Reset)
        reset(s, t, fc);
    else
        undo(s, t, fc);
    return true;
}

} // namespace tools
