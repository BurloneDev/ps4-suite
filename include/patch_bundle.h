// Archivos incluidos en la app: base de parches, si se compilo con ella
// (ver tools/get_patches.sh), y
// plugins oficiales de GoldHEN 1.188.
#pragma once
#include <string>

namespace bundle {
bool hasPatches();
bool find(const std::string &titleId, std::string *xml);
bool plugin(const std::string &name, std::string *data);
}
