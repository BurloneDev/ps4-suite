#include "fps_state.h"

#include <set>
#include "files.h"
#include "patch_bundle.h"

namespace fps {
namespace {

void say(State &s, MessageKind kind, const std::string &text) {
    s.kind = kind;
    s.message = text;
}

// Ni la app ni la consola tienen parches: hay que importarlos por USB.
bool noDatabase() {
    if (bundle::hasPatches())
        return false;
    std::vector<std::string> names;
    files::list(patches::kXmlDir, &names);
    for (const std::string &n : names)
        if (n.size() > 4 && n.compare(n.size() - 4, 4, ".xml") == 0)
            return false;
    return true;
}

void reload(State &s) {
    const std::string id = s.current() ? s.current()->id : "";
    s.games = scanGames();
    s.game = s.patch = 0;
    s.inPatches = false;
    for (size_t i = 0; i < s.games.size(); i++)
        if (s.games[i].id == id)
            s.game = static_cast<int>(i);
    s.noDatabase = noDatabase();
    s.gamePatch = patches::pluginState(patches::kGamePatch);
    s.fliprate = patches::pluginState(patches::kFliprateRemover);
}

// Lo que falta para que un parche activo tenga efecto.
std::string pending(const State &s) {
    if (!s.gamePatch.installed)
        return " Falta game_patch.prx: impórtalo por USB.";
    return s.gamePatch.active ? "" : " Pulsa Cuadrado para encender game_patch y que haga efecto.";
}

void describeGames(State &s) {
    int ready = 0, sixty = 0, others = 0;
    for (const Game &g : s.games) {
        ready += !g.patches.empty();
        sixty += profileAvailable(g, 60);
        others += !g.otherVersions.empty();
    }
    if (s.games.empty())
        say(s, MessageKind::Bad, "No se encontraron juegos instalados.");
    else if (s.noDatabase)
        say(s, MessageKind::Bad, "Falta la base de parches. Impórtala desde un USB con Triángulo.");
    else
        say(s, MessageKind::Info, std::to_string(s.games.size()) + " juegos: " +
            std::to_string(sixty) + " con 60 FPS, " + std::to_string(ready - sixty) +
            " con otros parches y " + std::to_string(others) +
            " con parches solo para otra versión." + (ready ? pending(s) : ""));
}

// Dos parches de FPS sobre el mismo ejecutable se pisarian: queda uno.
bool disableRivals(Game &g, const patches::Patch &keep) {
    bool ok = true;
    for (patches::Patch &p : g.patches)
        if (&p != &keep && p.fps && p.enabled && p.elf == keep.elf)
            ok = patches::setEnabled(&p, false) && ok;
    return ok;
}

void finish(State &s, bool ok, const std::string &done) {
    if (!ok) {
        say(s, MessageKind::Bad, "No se pudo guardar el cambio en /data/GoldHEN.");
        return;
    }
    const bool marked = patches::syncXml(s.current()->id);
    say(s, MessageKind::Good, done + pending(s) + (marked ? "" : " (El XML no se pudo marcar.)"));
}

void togglePatch(State &s) {
    Game &g = *s.current();
    patches::Patch &p = g.patches[s.patch];
    const bool enable = !p.enabled;
    bool ok = true;
    if (enable && p.fps)
        ok = disableRivals(g, p);
    ok = ok && patches::setEnabled(&p, enable);
    finish(s, ok, p.name + (enable ? ": activado." : ": desactivado."));
}

// Un parche por ejecutable; entre varios, evita los pensados para PS4 Pro.
patches::Patch *choose(Game &g, const std::string &elf, int fps) {
    patches::Patch *best = nullptr;
    for (patches::Patch &p : g.patches) {
        if (p.fps != fps || p.elf != elf)
            continue;
        if (p.enabled)
            return &p;
        if (!best || (best->name.find("Pro)") != std::string::npos &&
                      p.name.find("Pro)") == std::string::npos))
            best = &p;
    }
    return best;
}

void setProfile(State &s, int fps) {
    Game &g = *s.current();
    std::set<std::string> elfs;
    for (const patches::Patch &p : g.patches)
        if (p.fps)
            elfs.insert(p.elf);
    bool ok = true;
    for (const std::string &elf : elfs) {
        patches::Patch *chosen = fps ? choose(g, elf, fps) : nullptr;
        for (patches::Patch &p : g.patches)
            if (p.fps && p.elf == elf && p.enabled && &p != chosen)
                ok = patches::setEnabled(&p, false) && ok;
        if (chosen && !chosen->enabled)
            ok = ok && patches::setEnabled(chosen, true);
    }
    finish(s, ok, fps ? "Perfil de " + std::to_string(fps) + " FPS activado."
                      : "Perfil original: sin parche de FPS.");
}

void cycleProfile(State &s, int step) {
    const Game *g = s.current();
    if (!g || !profileAvailable(*g, 60)) {
        say(s, MessageKind::Bad, "Este juego no tiene parche de 60 FPS para su versión.");
        return;
    }
    constexpr int n = sizeof kProfiles / sizeof *kProfiles;
    int i = 0; // desde el original si el parche activo no es de ningun perfil
    for (int k = 0; k < n; k++)
        if (kProfiles[k] == currentProfile(*g))
            i = k;
    do
        i = (i + step + n) % n;
    while (!profileAvailable(*g, kProfiles[i]));
    setProfile(s, kProfiles[i]);
}

void togglePlugin(State &s, const char *plugin, patches::PluginState *state) {
    const bool enable = !state->active;
    if (enable && !state->installed) {
        say(s, MessageKind::Bad, std::string("Falta ") + plugin +
            " en /data/GoldHEN/plugins. Impórtalo por USB con Triángulo.");
        return;
    }
    if (!patches::writePluginState(plugin, enable)) {
        say(s, MessageKind::Bad, "No se pudo guardar plugins.ini.");
        return;
    }
    *state = patches::pluginState(plugin);
    std::string text = std::string(plugin) + (enable ? ": encendido." : ": apagado.");
    if (enable && state == &s.fliprate)
        text += " Afecta a todos los juegos; si uno va acelerado, apágalo.";
    say(s, MessageKind::Good, text);
}

void move(State &s, int step) {
    const Game *g = s.current();
    if (!g)
        return;
    int &index = s.inPatches ? s.patch : s.game;
    const int count = static_cast<int>(s.inPatches ? g->patches.size() : s.games.size());
    index = (index + step + count) % count;
    if (!s.inPatches)
        s.patch = 0;
}

} // namespace

bool profileAvailable(const Game &g, int fps) {
    if (!fps)
        return true;
    for (const patches::Patch &p : g.patches)
        if (p.fps == fps)
            return true;
    return false;
}

int currentProfile(const Game &g) {
    for (const patches::Patch &p : g.patches)
        if (p.enabled && p.fps)
            return p.fps;
    return 0;
}

void start(State &s) {
    const bool ok = patches::ensureFolders() && patches::installBundledPlugins();
    reload(s);
    if (ok)
        describeGames(s);
    else
        say(s, MessageKind::Bad, "No se pudo escribir en /data/GoldHEN. ¿Está GoldHEN cargado?");
}

void rescan(State &s) {
    patches::ImportResult r;
    for (const char *usb : {"/mnt/usb0", "/mnt/usb1"}) {
        r = patches::importFrom(usb);
        if (r.usbFound)
            break;
    }
    reload(s);
    describeGames(s);
    if (!r.usbFound) {
        s.message = "Sin USB. " + s.message;
        return;
    }
    const std::string what = "USB: " + std::to_string(r.xml) + " XML y " + std::to_string(r.prx) +
                             " PRX copiados, " + std::to_string(r.unchanged) + " sin cambios";
    if (r.failed)
        say(s, MessageKind::Bad, what + ", " + std::to_string(r.failed) + " con error.");
    else
        say(s, MessageKind::Good, what + "." + pending(s));
}

bool handle(State &s, uint32_t a) {
    const Game *g = s.current();
    if (a & input::Circle) {
        if (!s.inPatches)
            return false;
        s.inPatches = false;
    } else if (a & input::Triangle) {
        rescan(s);
    } else if (a & input::Square) {
        togglePlugin(s, patches::kGamePatch, &s.gamePatch);
    } else if (a & input::Options) {
        togglePlugin(s, patches::kFliprateRemover, &s.fliprate);
    } else if (a & (input::L2 | input::R2)) {
        cycleProfile(s, a & input::R2 ? 1 : -1);
    } else if (a & (input::Up | input::Down)) {
        move(s, a & input::Down ? 1 : -1);
    } else if (a & input::Left) {
        s.inPatches = false;
    } else if ((a & input::Cross) && s.inPatches) {
        togglePatch(s);
    } else if (a & (input::Cross | input::Right)) {
        if (g && !g->patches.empty())
            s.inPatches = true;
        else if (g)
            say(s, MessageKind::Info, "Este juego no tiene parches para la versión " + g->version + ".");
    }
    return true;
}

} // namespace fps
