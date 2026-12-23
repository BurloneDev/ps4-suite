// Lector de param.sfo, suelto o dentro de un .pkg instalado.
#pragma once
#include <stdint.h>
#include <string>

namespace sfo {

struct Info { std::string titleId, title, version; };

bool parse(const std::string &data, Info *out);
bool readFromFile(const std::string &path, Info *out);
bool readFromPkg(const std::string &path, Info *out);

} // namespace sfo
