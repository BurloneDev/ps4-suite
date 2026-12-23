// Parches XML de GoldHEN, su activacion y plugins.ini.
#pragma once
#include <stdint.h>
#include <string>
#include <vector>

namespace patches {

extern const char kXmlDir[], kSettingsDir[], kPluginsDir[], kPluginsIni[];
extern const char kGamePatch[], kFliprateRemover[];

struct Patch {
    std::string title, name, note, author, version, elf;
    uint64_t hash = 0;      // nombre del archivo de ajuste que lee game_patch.prx
    bool enabled = false;
    bool highlighted = false; // habla de FPS, framerate o resolucion
    int fps = 0;              // 30, 60, 120, o 0 si no fija la tasa de cuadros
};

// --- Logica pura -----------------------------------------------------------
std::string xmlPath(const std::string &titleId);
bool isTitleId(const std::string &s);
bool versionMatches(const std::string &patchVersion, const std::string &gameVersion);
int fpsOf(const std::string &patchName);
bool isHighlighted(const std::string &patchName);
uint64_t settingHash(const Patch &p, const std::string &path);
bool parse(const std::string &xml, const std::string &path, std::vector<Patch> *out,
           std::vector<std::string> *titleIds = nullptr);
// Pone isEnabled en cada <Metadata>, en orden, sin tocar el resto del texto.
bool markEnabled(const std::string &xml, const std::vector<bool> &enabled, std::string *out);

bool pluginActive(const std::string &ini, const std::string &plugin);
std::string setPluginActive(const std::string &ini, const std::string &plugin, bool active);

// --- Disco -----------------------------------------------------------------
bool load(const std::string &titleId, std::vector<Patch> *out);   // todas las versiones
// Instala el XML incluido en la app si el de la consola falta o no sirve para
// esa version y el incluido si. El anterior queda como .xml.bak.
void installBundled(const std::string &titleId, const std::string &gameVersion);
bool setEnabled(Patch *patch, bool enabled);
// Refleja en el XML el estado real. Es informativo: el plugin no lo lee.
bool syncXml(const std::string &titleId);

struct PluginState { bool installed = false, active = false; };
bool installBundledPlugins(); // solo los que falten; no los enciende
PluginState pluginState(const std::string &plugin);
bool writePluginState(const std::string &plugin, bool active); // con copia .bak
bool ensureFolders();

struct ImportResult { bool usbFound = false; int xml = 0, prx = 0, unchanged = 0, failed = 0; };
ImportResult importFrom(const std::string &usbRoot);

} // namespace patches
