#include "backup.h"

#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <vector>
#include "files.h"
#include "patch_manager.h"

namespace backup {

const char kUsbFolder[] = "/PS4Suite", kUsbName[] = "/PS4Suite/respaldo.psb",
           kUndoFile[] = "/data/ps4suite/anterior.psb";

namespace {

constexpr char kHeader[] = "PS4SUITE 1\n";
constexpr size_t kSumSize = 21; // "fin " + 16 cifras + "\n"

std::string sum(const std::string &data) { // FNV-1a: detecta archivos cortados o dañados
    uint64_t h = 0xcbf29ce484222325ULL;
    for (const char c : data)
        h = (h ^ static_cast<uint8_t>(c)) * 0x100000001b3ULL;
    char text[32];
    snprintf(text, sizeof text, "fin %016" PRIx64 "\n", h);
    return text;
}

bool isSettingName(const std::string &n) {
    if (n.size() != 22 || n.compare(0, 2, "0x") != 0 || n.compare(18, 4, ".txt") != 0)
        return false;
    return n.find_first_not_of("0123456789abcdefABCDEF", 2) == 18;
}
bool isXmlName(const std::string &n) {
    return n.size() == 13 && n.compare(9, 4, ".xml") == 0 && patches::isTitleId(n.substr(0, 9));
}
std::string settingPath(const std::string &name) { return std::string(patches::kSettingsDir) + "/" + name; }
std::string xmlPath(const std::string &name) { return std::string(patches::kXmlDir) + "/" + name; }

std::vector<std::string> listNames(const char *dir, bool (*valid)(const std::string &)) {
    std::vector<std::string> all, out;
    files::list(dir, &all);
    for (const std::string &n : all)
        if (valid(n))
            out.push_back(n);
    return out;
}
bool isOn(const std::string &name) {
    std::string v;
    return files::read(settingPath(name), &v) && !v.empty() && v[0] == '1';
}

void entry(std::string *out, const std::string &kind, const std::string &name, const std::string &data) {
    *out += kind + " " + name + " " + std::to_string(data.size()) + "\n" + data + "\n";
}

} // namespace

Archive collect(const settings::Data &s, bool withXml) {
    Archive a;
    a.settings = s;
    a.hasPlugins = files::read(patches::kPluginsIni, &a.plugins);
    for (const std::string &n : listNames(patches::kSettingsDir, isSettingName))
        if (isOn(n))
            a.enabled.insert(n);
    if (withXml)
        for (const std::string &n : listNames(patches::kXmlDir, isXmlName))
            files::read(xmlPath(n), &a.xml[n]);
    return a;
}

std::string pack(const Archive &a) {
    std::string out = kHeader;
    entry(&out, "ajustes", "suite", settings::format(a.settings));
    if (a.hasPlugins)
        entry(&out, "plugins", "ini", a.plugins);
    for (const std::string &n : a.enabled)
        entry(&out, "parche", n, "1");
    for (const auto &x : a.xml)
        entry(&out, "xml", x.first, x.second);
    return out + sum(out);
}

bool unpack(const std::string &data, Archive *out) {
    const size_t header = sizeof kHeader - 1;
    if (data.size() < header + kSumSize || data.compare(0, header, kHeader) != 0)
        return false;
    const size_t end = data.size() - kSumSize;
    if (sum(data.substr(0, end)) != data.substr(end))
        return false;
    Archive a;
    for (size_t at = header; at < end;) {
        const size_t line = data.find('\n', at);
        const size_t first = data.find(' ', at);
        const size_t second = first < line ? data.find(' ', first + 1) : std::string::npos;
        if (line == std::string::npos || second == std::string::npos || second > line)
            return false;
        const std::string kind = data.substr(at, first - at), name = data.substr(first + 1, second - first - 1);
        const size_t size = strtoull(data.c_str() + second + 1, nullptr, 10), body = line + 1;
        if (size >= end - body + 1 || body + size >= end || data[body + size] != '\n')
            return false;
        const std::string value = data.substr(body, size);
        if (kind == "ajustes") {
            a.settings = settings::parse(value);
        } else if (kind == "plugins") {
            a.hasPlugins = true;
            a.plugins = value;
        } else if (kind == "parche" && isSettingName(name)) {
            a.enabled.insert(name);
        } else if (kind == "xml" && isXmlName(name)) {
            a.xml[name] = value;
        } else {
            return false; // nunca se escribe una ruta que no sea de las conocidas
        }
        at = body + size + 1;
    }
    *out = a;
    return true;
}

bool setPatches(const std::set<std::string> &enabled, int *changed) {
    bool ok = true;
    std::set<std::string> names = enabled;
    for (const std::string &n : listNames(patches::kSettingsDir, isSettingName))
        names.insert(n);
    *changed = 0;
    for (const std::string &n : names) {
        const bool on = enabled.count(n) != 0;
        if (isOn(n) == on)
            continue;
        if (files::writeAtomic(settingPath(n), on ? "1\n" : "0\n"))
            ++*changed;
        else
            ok = false;
    }
    if (*changed) // el isEnabled de los XML es informativo
        for (const std::string &n : listNames(patches::kXmlDir, isXmlName))
            patches::syncXml(n.substr(0, 9));
    return ok;
}

bool apply(const Archive &a, int *changed) {
    bool ok = patches::ensureFolders();
    for (const auto &x : a.xml)
        if (!files::exists(xmlPath(x.first)))
            ok = files::writeAtomic(xmlPath(x.first), x.second) && ok;
    if (a.hasPlugins) {
        if (!files::exists(patches::kPluginsIni)) {
            ok = files::writeAtomic(patches::kPluginsIni, a.plugins) && ok;
        } else {
            // Solo los dos plugins de la suite: los demas pueden haber cambiado.
            for (const char *p : {patches::kGamePatch, patches::kFliprateRemover}) {
                const bool on = patches::pluginActive(a.plugins, p);
                if (patches::pluginState(p).active != on)
                    ok = patches::writePluginState(p, on) && ok;
            }
        }
    }
    return setPatches(a.enabled, changed) && ok;
}

} // namespace backup
