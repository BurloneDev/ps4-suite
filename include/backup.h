// Respaldo en un solo archivo: ajustes, plugins y parches activados.
#pragma once
#include <stdint.h>
#include <map>
#include <set>
#include <string>
#include "settings.h"

namespace backup {

extern const char kUsbFolder[], kUsbName[], kUndoFile[];

struct Archive {
    settings::Data settings;
    bool hasPlugins = false;
    std::string plugins;                    // plugins.ini completo
    std::set<std::string> enabled;          // ajustes activos: 0x<hash>.txt
    std::map<std::string, std::string> xml; // <TitleID>.xml de los parches instalados
};

Archive collect(const settings::Data &s, bool withXml); // estado actual de la consola
std::string pack(const Archive &a);
bool unpack(const std::string &data, Archive *out); // false si esta incompleto o alterado

// Deja activos solo los parches de la lista. changed cuenta los que cambiaron.
bool setPatches(const std::set<std::string> &enabled, int *changed);
// Restaura plugins y parches. No borra nada ni reemplaza XML que ya existan.
bool apply(const Archive &a, int *changed);

} // namespace backup
