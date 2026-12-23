#include "patch_manager.h"

#include <inttypes.h>
#include <stdio.h>
#include <string.h>
#include "../third_party/tinyxml2.h"
#include "files.h"
#include "patch_bundle.h"

namespace patches {

#define GOLDHEN "/data/GoldHEN"
const char kXmlDir[] = GOLDHEN "/patches/xml", kSettingsDir[] = GOLDHEN "/patches/settings",
           kPluginsDir[] = GOLDHEN "/plugins", kPluginsIni[] = GOLDHEN "/plugins.ini";
const char kGamePatch[] = "game_patch.prx", kFliprateRemover[] = "fliprate_remover.prx";

namespace {

std::string lower(std::string s) {
    for (char &c : s)
        if (c >= 'A' && c <= 'Z')
            c += 'a' - 'A';
    return s;
}
bool contains(const std::string &s, const char *word) { return s.find(word) != std::string::npos; }
bool startsWith(const std::string &s, const char *p) { return s.compare(0, strlen(p), p) == 0; }
bool endsWith(const std::string &s, const std::string &e) {
    return s.size() >= e.size() && s.compare(s.size() - e.size(), e.size(), e) == 0;
}
std::string trim(const std::string &s) {
    const size_t a = s.find_first_not_of(" \t\r\n"), b = s.find_last_not_of(" \t\r\n");
    return a == std::string::npos ? "" : s.substr(a, b - a + 1);
}
const char *attribute(const tinyxml2::XMLElement *e, const char *name) {
    const char *v = e->Attribute(name);
    return v ? v : "";
}
bool isSpace(char c) { return c == ' ' || c == '\t' || c == '\r' || c == '\n'; }

std::string settingPath(uint64_t hash) {
    char name[32];
    snprintf(name, sizeof name, "/0x%016" PRIx64 ".txt", hash);
    return std::string(kSettingsDir) + name;
}
bool settingEnabled(uint64_t hash) {
    std::string s;
    return files::read(settingPath(hash), &s) && !s.empty() && s[0] == '1';
}

// Estado actual de cada parche reflejado en el texto del XML.
bool withCurrentState(const std::string &xml, const std::string &path, std::string *out) {
    std::vector<Patch> list;
    if (!parse(xml, path, &list))
        return false;
    std::vector<bool> enabled;
    for (const Patch &p : list)
        enabled.push_back(settingEnabled(p.hash));
    return markEnabled(xml, enabled, out);
}

} // namespace

std::string xmlPath(const std::string &titleId) {
    return std::string(kXmlDir) + "/" + titleId + ".xml";
}

bool isTitleId(const std::string &s) {
    if (s.size() != 9)
        return false;
    for (int i = 0; i < 9; i++)
        if (i < 4 ? (s[i] < 'A' || s[i] > 'Z') : (s[i] < '0' || s[i] > '9'))
            return false;
    return true;
}

// "mask" y "all" son parches que buscan un patron: valen para toda version.
bool versionMatches(const std::string &patch, const std::string &game) {
    return patch == game || startsWith(patch, "mask") || startsWith(patch, "all");
}

int fpsOf(const std::string &patchName) {
    const std::string n = lower(patchName);
    const bool fps = contains(n, "fps") || contains(n, "framerate");
    if (!fps || contains(n, "stats"))
        return 0;
    if (contains(n, "120"))
        return 120; // sin perfil propio, pero incompatible con los de 30 y 60
    if (contains(n, "60 fps") || contains(n, "60fps"))
        return 60;
    if (contains(n, "unlock") || contains(n, "remove") || contains(n, "uncap"))
        return 60; // sin limite: la pantalla lo deja en 60
    return contains(n, "30 fps") || contains(n, "30fps") ? 30 : 0;
}

bool isHighlighted(const std::string &patchName) {
    const std::string n = lower(patchName);
    return contains(n, "fps") || contains(n, "framerate") || contains(n, "resolution");
}

// Igual que patch_hash_calc de game_patch.prx, con su limite de 255 bytes.
uint64_t settingHash(const Patch &p, const std::string &path) {
    const std::string s = (p.title + p.name + p.version + path + p.elf).substr(0, 255);
    uint64_t hash = 5381;
    for (char c : s)
        hash = (hash * 33) ^ static_cast<uint32_t>(static_cast<int>(static_cast<signed char>(c)));
    return hash;
}

bool parse(const std::string &xml, const std::string &path, std::vector<Patch> *out,
           std::vector<std::string> *titleIds) {
    tinyxml2::XMLDocument doc;
    if (doc.Parse(xml.data(), xml.size()) != tinyxml2::XML_SUCCESS)
        return false;
    const tinyxml2::XMLElement *root = doc.FirstChildElement("Patch");
    if (!root)
        return false;
    out->clear();
    for (auto *m = root->FirstChildElement("Metadata"); m; m = m->NextSiblingElement("Metadata")) {
        Patch p;
        p.title = attribute(m, "Title");
        p.name = attribute(m, "Name");
        p.note = attribute(m, "Note");
        p.author = attribute(m, "Author");
        p.version = attribute(m, "AppVer");
        p.elf = attribute(m, "AppElf");
        p.hash = settingHash(p, path);
        p.fps = fpsOf(p.name);
        p.highlighted = isHighlighted(p.name);
        out->push_back(p);
    }
    if (titleIds) {
        titleIds->clear();
        if (auto *t = root->FirstChildElement("TitleID"))
            for (auto *id = t->FirstChildElement("ID"); id; id = id->NextSiblingElement("ID"))
                if (id->GetText() && isTitleId(trim(id->GetText())))
                    titleIds->push_back(trim(id->GetText()));
    }
    return !out->empty();
}

bool markEnabled(const std::string &xml, const std::vector<bool> &enabled, std::string *out) {
    static const char kTag[] = "<Metadata", kAttr[] = "isEnabled";
    std::string result;
    size_t copied = 0, index = 0, i = 0;
    while (i < xml.size()) {
        if (xml.compare(i, 4, "<!--") == 0) {
            const size_t end = xml.find("-->", i);
            if (end == std::string::npos)
                return false;
            i = end + 3;
            continue;
        }
        const size_t tagEnd = i + sizeof kTag - 1;
        if (xml.compare(i, sizeof kTag - 1, kTag) != 0 || tagEnd >= xml.size() ||
            !(isSpace(xml[tagEnd]) || xml[tagEnd] == '>')) {
            i++;
            continue;
        }
        if (index >= enabled.size())
            return false;
        const std::string value = enabled[index++] ? "true" : "false";
        // Recorre los atributos respetando las comillas.
        size_t p = tagEnd, valueStart = 0, valueEnd = 0;
        while (p < xml.size() && xml[p] != '>') {
            if (isSpace(xml[p]) || xml[p] == '/') {
                p++;
                continue;
            }
            const size_t name = p;
            while (p < xml.size() && !isSpace(xml[p]) && xml[p] != '=')
                p++;
            const std::string key = xml.substr(name, p - name);
            const size_t open = xml.find_first_of("\"'", p);
            const size_t close = open == std::string::npos ? open : xml.find(xml[open], open + 1);
            if (close == std::string::npos)
                return false;
            if (key == kAttr) {
                valueStart = open + 1;
                valueEnd = close;
            }
            p = close + 1;
        }
        if (valueStart) {
            result.append(xml, copied, valueStart - copied).append(value);
            copied = valueEnd;
        } else {
            result.append(xml, copied, tagEnd - copied);
            result.append(" ").append(kAttr).append("=\"").append(value).append("\"");
            copied = tagEnd;
        }
        i = p;
    }
    if (index != enabled.size())
        return false;
    result.append(xml, copied, std::string::npos);
    *out = result;
    return true;
}

// --- plugins.ini ------------------------------------------------------------
namespace {

struct IniLine { size_t start, end; bool commented, active, isDefaultHeader; };

// Lineas de [default] que nombran el plugin, y las cabeceras [default].
std::vector<IniLine> findLines(const std::string &ini, const std::string &plugin) {
    std::vector<IniLine> found;
    bool inDefault = false;
    for (size_t start = 0; start < ini.size();) {
        size_t end = ini.find('\n', start);
        end = end == std::string::npos ? ini.size() : end + 1;
        std::string line = trim(ini.substr(start, end - start));
        const bool commented = !line.empty() && line[0] == ';';
        if (commented)
            line = trim(line.substr(1));
        line = trim(line.substr(0, line.find(';')));
        if (!commented && !line.empty() && line[0] == '[') {
            inDefault = startsWith(line, "[default]");
            if (inDefault)
                found.push_back({start, end, false, false, true});
        } else if (inDefault) {
            const size_t eq = line.find('=');
            const std::string key = trim(line.substr(0, eq));
            const std::string value = eq == std::string::npos ? "" : trim(line.substr(eq + 1));
            if (endsWith(key, "/" + plugin) && key[0] == '/') {
                // Los mismos valores que acepta el cargador de GoldHEN.
                const bool on = value.empty() || startsWith(value, "on") ||
                                startsWith(value, "true") || startsWith(value, "1");
                found.push_back({start, end, commented, !commented && on, false});
            }
        }
        start = end;
    }
    return found;
}

} // namespace

bool pluginActive(const std::string &ini, const std::string &plugin) {
    for (const IniLine &l : findLines(ini, plugin))
        if (l.active)
            return true;
    return false;
}

std::string setPluginActive(const std::string &ini, const std::string &plugin, bool active) {
    if (pluginActive(ini, plugin) == active)
        return ini;
    const std::string entry = std::string(kPluginsDir) + "/" + plugin + "\n";
    const std::vector<IniLine> lines = findLines(ini, plugin);
    std::string out = ini;
    if (!active) {
        for (size_t i = lines.size(); i-- > 0;) // de atras adelante: no mueve posiciones
            if (lines[i].active)
                out.insert(lines[i].start, ";");
        return out;
    }
    for (const IniLine &l : lines)
        if (!l.isDefaultHeader)
            return out.replace(l.start, l.end - l.start, entry);
    for (const IniLine &l : lines)
        if (l.isDefaultHeader) {
            const bool newline = ini[l.end - 1] == '\n';
            return out.insert(l.end, newline ? entry : "\n" + entry);
        }
    if (!out.empty() && out.back() != '\n')
        out += "\n";
    return out + (out.empty() ? "" : "\n") + "[default]\n" + entry;
}

// --- Disco --------------------------------------------------------------------
bool load(const std::string &titleId, std::vector<Patch> *out) {
    std::string xml;
    if (!files::read(xmlPath(titleId), &xml) || !parse(xml, xmlPath(titleId), out))
        return false;
    for (Patch &p : *out)
        p.enabled = settingEnabled(p.hash);
    return true;
}

void installBundled(const std::string &titleId, const std::string &gameVersion) {
    const std::string path = xmlPath(titleId);
    const auto fits = [&](const std::string &xml) {
        std::vector<Patch> list;
        if (parse(xml, path, &list))
            for (const Patch &p : list)
                if (versionMatches(p.version, gameVersion))
                    return true;
        return false;
    };
    std::string current, bundled, marked;
    const bool present = files::read(path, &current);
    if ((present && fits(current)) || !bundle::find(titleId, &bundled) ||
        (present && !fits(bundled)) || !withCurrentState(bundled, path, &marked))
        return;
    if (!present || files::writeAtomic(path + ".bak", current))
        files::writeAtomic(path, marked);
}

bool setEnabled(Patch *patch, bool enabled) {
    if (!files::writeAtomic(settingPath(patch->hash), enabled ? "1\n" : "0\n"))
        return false;
    patch->enabled = enabled;
    return true;
}

bool syncXml(const std::string &titleId) {
    const std::string path = xmlPath(titleId);
    std::string xml, marked;
    if (!files::read(path, &xml) || !withCurrentState(xml, path, &marked))
        return false;
    return marked == xml || files::writeAtomic(path, marked);
}

bool installBundledPlugins() {
    bool ok = true;
    for (const char *name : {kGamePatch, kFliprateRemover}) {
        const std::string path = std::string(kPluginsDir) + "/" + name;
        std::string data;
        if (!files::exists(path) && bundle::plugin(name, &data))
            ok = files::writeAtomic(path, data) && ok;
    }
    return ok;
}

PluginState pluginState(const std::string &plugin) {
    PluginState s;
    s.installed = files::exists(std::string(kPluginsDir) + "/" + plugin);
    std::string ini;
    s.active = files::read(kPluginsIni, &ini) && pluginActive(ini, plugin);
    return s;
}

bool writePluginState(const std::string &plugin, bool active) {
    std::string ini;
    if (files::exists(kPluginsIni)) {
        // Si existe pero no se puede leer o copiar, no se toca.
        if (!files::read(kPluginsIni, &ini) ||
            !files::writeAtomic(std::string(kPluginsIni) + ".bak", ini))
            return false;
    }
    const std::string changed = setPluginActive(ini, plugin, active);
    return changed == ini || files::writeAtomic(kPluginsIni, changed);
}

bool ensureFolders() {
    bool ok = true;
    for (const char *d : {GOLDHEN, kPluginsDir, GOLDHEN "/patches", kXmlDir, kSettingsDir})
        ok = files::makeDir(d) && ok;
    return ok;
}

// --- USB ------------------------------------------------------------------------
namespace {

enum class Copy { Written, Same, Failed };

Copy writeIfChanged(const std::string &path, const std::string &data) {
    std::string current;
    if (files::read(path, &current) && current == data)
        return Copy::Same;
    return files::writeAtomic(path, data) ? Copy::Written : Copy::Failed;
}

void count(Copy c, int *written, ImportResult *r) {
    (c == Copy::Written ? *written : c == Copy::Same ? r->unchanged : r->failed)++;
}

void importXml(const std::string &path, const std::string &name, ImportResult *r) {
    std::string xml;
    std::vector<Patch> list;
    std::vector<std::string> ids;
    if (!files::read(path, &xml) || !parse(xml, "", &list, &ids)) {
        r->failed++;
        return;
    }
    // game_patch.prx solo busca <TitleID>.xml. Los archivos del repositorio se
    // llaman por juego (p. ej. Bloodborne-Orbis.xml): se crea uno por cada ID.
    const std::string base = name.substr(0, name.size() - 4);
    if (isTitleId(base))
        ids = {base};
    if (ids.empty())
        r->failed++;
    for (const std::string &id : ids) {
        std::string marked;
        if (withCurrentState(xml, xmlPath(id), &marked))
            count(writeIfChanged(xmlPath(id), marked), &r->xml, r);
        else
            r->failed++;
    }
}

void importPrx(const std::string &path, const std::string &name, ImportResult *r) {
    std::string data;
    const bool ok = files::read(path, &data) && data.size() > 64 &&
                    (startsWith(data, "\x4F\x15\x3D\x1D") || startsWith(data, "\x7F" "ELF"));
    if (ok)
        count(writeIfChanged(std::string(kPluginsDir) + "/" + name, data), &r->prx, r);
    else
        r->failed++;
}

} // namespace

ImportResult importFrom(const std::string &usbRoot) {
    ImportResult r;
    // La raiz, y patches/xml por si se descomprimio ahi el patch1.zip oficial.
    for (const std::string &dir : {usbRoot, usbRoot + "/patches/xml"}) {
        std::vector<std::string> names;
        if (!files::list(dir, &names))
            continue;
        r.usbFound = true;
        for (const std::string &n : names) {
            if (n[0] == '.')
                continue; // restos de macOS (._archivo)
            const std::string l = lower(n);
            if (endsWith(l, ".xml"))
                importXml(dir + "/" + n, n, &r);
            else if (endsWith(l, ".prx"))
                importPrx(dir + "/" + n, l, &r);
        }
    }
    return r;
}

} // namespace patches
