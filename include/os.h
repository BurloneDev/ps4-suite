// Lo minimo que la logica necesita del sistema. En la consola lo implementa
// os_ps4.cpp; en las pruebas de PC, tests/os_posix.cpp.
#pragma once
#include <stddef.h>
#include <stdint.h>
#include <string>
#include <vector>

namespace os {

enum class Kind { File, Dir, Other };
struct Info { Kind kind; int64_t size; int64_t mtime; };
struct Entry { std::string name; Kind kind; bool kindKnown; };

// No sigue enlaces simbolicos: en un enlace devuelve false.
bool info(const std::string &path, Info *out);
bool list(const std::string &dir, std::vector<Entry> *out); // sin . ni ..
bool removeFile(const std::string &path);
bool removeEmptyDir(const std::string &path);

// direct pide leer o escribir sin pasar por la cache de RAM.
int openRead(const std::string &path, bool direct);
int openWrite(const std::string &path, bool direct); // crea o vacia
int64_t read(int fd, void *buf, size_t size);
int64_t write(int fd, const void *buf, size_t size);
bool seek(int fd, int64_t offset);
bool sync(int fd);
bool close(int fd);

struct Space { uint64_t total, used, available; };
// Si falla, why explica que llamada fallo y con que errno, para verlo en pantalla.
bool userSpace(Space *out, std::string *why); // particion /user
bool mountSpace(const std::string &path, Space *out); // false si no hay nada montado ahi
std::string modelName();  // "CUH-2215B", o una descripcion
std::string firmware();   // "14.02", o vacio
std::string localIp();    // vacio sin conexion. No envia nada a la red
bool sysctlNumber(const char *name, uint64_t *out, int *error);
bool freePages(uint64_t *out);  // paginas libres segun vm.vmtotal
bool appMemory(uint64_t *total, uint64_t *available); // reserva para juegos y apps
uint64_t uptimeUs();   // reloj monotono desde el arranque
int64_t wallClock();   // segundos desde 1970

} // namespace os
