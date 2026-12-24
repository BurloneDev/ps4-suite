#include "ui.h"
#include "ui_common.h"

#include <algorithm>

namespace {

constexpr int kListW = 780, kPanelH = kBottom - kTop;
constexpr int kRight = 890, kRightW = 950;

void gameList(Canvas &c, const fps::State &s) {
    constexpr int kRowH = 88, kRows = 7;
    card(c, kLeft, kTop, kListW, kPanelH);
    const int count = static_cast<int>(s.games.size());
    if (!count)
        c.text(kLeft + 40, kTop + 30, "Sin juegos detectados", kFontMedium, kDim, kPanel);
    const int first = firstRow(s.game, count, kRows);
    for (int i = first; i < std::min(count, first + kRows); i++) {
        const Game &g = s.games[i];
        const int y = kTop + 8 + (i - first) * kRowH;
        const bool selected = i == s.game, none = g.patches.empty(), on = g.anyEnabled();
        const Color bg = selected ? (s.inPatches ? kChip : kSelected) : kPanel;
        if (selected)
            row(c, kLeft + 8, y, kListW - 32, kRowH - 4, bg, true);
        const int left = badge(c, kLeft + kListW - 40, y + 22,
                               none ? (g.otherVersions.empty() ? "Sin parche" : "Otra versión") : on ? "Activo" : "Disponible",
                               none ? kDim : on ? kGreen : kYellow);
        c.textFit(kLeft + 36, y + 3, left - kLeft - 56, g.title, kFontMedium, none ? kDim : kText, bg);
        c.text(kLeft + 36, y + 47, g.id + " · v" + g.version, kFontSmall, none ? kFaint : kDim, bg);
    }
    scrollBar(c, kLeft + kListW - 16, kTop + 14, kPanelH - 28, first, kRows, count);
}

void profiles(Canvas &c, const Game &g, int y) {
    const int current = fps::currentProfile(g);
    int x = kRight + 36;
    for (int fps : fps::kProfiles) {
        const bool available = fps::profileAvailable(g, fps), active = fps == current;
        const Color bg = active ? kAccent : kChip;
        const Color fg = active ? kBg : available ? kText : kFaint;
        c.round(x, y, 280, 88, 14, bg);
        c.text(x + 24, y + 5, fps ? std::to_string(fps) + " FPS" : "Original", kFontMedium, fg, bg);
        c.text(x + 24, y + 48, active ? "En uso" : available ? "Disponible" : "No existe",
               kFontSmall, fg, bg);
        x += 300;
    }
}

void patchRows(Canvas &c, const fps::State &s, const Game &g, int y) {
    constexpr int kRowH = 54, kRows = 4;
    const int count = static_cast<int>(g.patches.size());
    const int first = firstRow(s.patch, count, kRows);
    for (int i = first; i < std::min(count, first + kRows); i++) {
        const patches::Patch &p = g.patches[i];
        const int rowY = y + (i - first) * kRowH;
        const bool selected = s.inPatches && i == s.patch;
        const Color bg = selected ? kSelected : kPanel;
        if (selected)
            row(c, kRight + 8, rowY, kRightW - 32, kRowH - 4, bg, true);
        const std::string name = p.elf == "eboot.bin" || p.elf.empty() ? p.name
                                                                     : p.name + " · " + p.elf;
        const int left = badge(c, kRight + kRightW - 40, rowY + 6, p.enabled ? "Activo" : "Apagado",
                               p.enabled ? kGreen : kDim);
        c.textFit(kRight + 36, rowY + 8, left - kRight - 56, name, p.highlighted ? kFontStrong : kFontSmall,
                  p.highlighted ? kText : kDim, bg);
    }
    scrollBar(c, kRight + kRightW - 16, y, kRowH * kRows, first, kRows, count);
}

void details(Canvas &c, const fps::State &s) {
    card(c, kRight, kTop, kRightW, kPanelH);
    const Game *g = s.current();
    if (!g)
        return;
    const int x = kRight + 36, w = kRightW - 72;
    c.textFit(x, kTop + 16, w, g->title, kFontMedium, kText, kPanel);
    c.text(x, kTop + 62, "Title ID " + g->id + " · Versión " + g->version, kFontSmall, kDim, kPanel);
    if (g->patches.empty()) {
        const std::string why = s.noDatabase
            ? "Descarga patch1.zip de github.com/illusion0001/PS4-PS5-Game-Patch, descomprímelo en la raíz de un USB, conéctalo y pulsa Triángulo."
            : g->otherVersions.empty()
            ? "La base de parches no tiene ninguno para este juego."
            : "Hay parches, pero para la versión " + g->otherVersions + " y tienes la " + g->version + ". Hace falta la misma versión del juego.";
        c.text(x, kTop + 130, s.noDatabase ? "Falta la base de parches" : g->otherVersions.empty() ? "Sin parches" : "Versión distinta", kFontMedium, kYellow, kPanel);
        c.textWrap(x, kTop + 190, w, 4, why, kFontSmall, kDim, kPanel);
        return;
    }
    profiles(c, *g, kTop + 110);
    patchRows(c, s, *g, kTop + 215);
    const patches::Patch &p = g->patches[s.patch];
    const int y = kTop + 450;
    c.rect(x, y - 10, w, 2, kChip);
    std::string info = p.author.empty() ? "" : "Autor: " + p.author + ". ";
    info += p.note.empty() ? "Sin notas del autor." : p.note;
    std::replace(info.begin(), info.end(), '\n', ' ');
    c.textFit(x, y, w, p.name, kFontStrong, kText, kPanel);
    c.textWrap(x, y + 34, w, 4, info, kFontSmall, kDim, kPanel);
}

// Boton y estado de un plugin. Solo se avisa en rojo o amarillo si hace falta.
int plugin(Canvas &c, int x, const char *button, const char *name, const patches::PluginState &p, bool needed) {
    return hintToggle(c, x, kHintY2, button, name, !p.installed ? "No instalado" : p.active ? "Encendido" : "Apagado",
                      p.active && p.installed ? kGreen : !needed ? kDim : p.installed ? kYellow : kRed);
}
} // namespace

void drawFps(Canvas &c, const fps::State &s) {
    gameList(c, s);
    details(c, s);
    messageBar(c, s.message, s.kind == fps::MessageKind::Good ? kGreen
                           : s.kind == fps::MessageKind::Bad ? kRed : kText);
    int x = hint(c, kLeft, kHintY, "L2/R2", "Original o 60 FPS");
    x = hint(c, x, kHintY, "D", "Navegar");
    x = hint(c, x, kHintY, "X", s.inPatches ? "Activar o desactivar" : "Ver parches");
    hint(c, x, kHintY, "T", "Buscar de nuevo e importar USB");
    x = plugin(c, kLeft, "S", "game_patch", s.gamePatch, true);
    plugin(c, x, "OPTIONS", "fliprate_remover", s.fliprate, false);
}
