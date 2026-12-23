// Archivos incluidos en la app: base de parches (ver tools/make_bundle.py) y
// plugins oficiales de GoldHEN 1.188.
#pragma once
#include <string>

namespace bundle {
bool find(const std::string &titleId, std::string *xml);
bool plugin(const std::string &name, std::string *data);
}
