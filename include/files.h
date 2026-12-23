// Acceso a archivos. En la consola lo implementa files_ps4.cpp; en las
// pruebas de PC, tests/files_posix.cpp.
#pragma once
#include <stddef.h>
#include <stdint.h>
#include <string>
#include <vector>

namespace files {

bool exists(const std::string &path);
bool read(const std::string &path, std::string *out);
bool readAt(const std::string &path, int64_t offset, void *buf, size_t size);
bool list(const std::string &dir, std::vector<std::string> *names); // sin . ni ..
bool makeDir(const std::string &path);                              // ok si ya existe

// Escribe en un temporal del mismo directorio, lo fuerza a disco y lo
// renombra: el archivo final es siempre el viejo completo o el nuevo completo.
bool writeAtomic(const std::string &path, const std::string &data);

// Para un USB en FAT32 o exFAT, sin permisos ni reemplazo al renombrar: escribe
// en un temporal, lo relee para comprobarlo y despues ocupa el lugar del viejo.
bool writeExternal(const std::string &path, const std::string &data);

} // namespace files
