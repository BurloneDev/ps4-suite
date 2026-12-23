// Prueba de disco: escritura y lectura seguidas, y tiempo de acceso.
#pragma once
#include <stdint.h>
#include <functional>
#include <string>

namespace bench {

extern const std::string kPath; // /user/temp_bench.bin
constexpr uint64_t kFileBytes = 256ull * 1024 * 1024;
constexpr uint64_t kReserveBytes = 1024ull * 1024 * 1024; // margen libre exigido

enum class Status { Ok, NoSpace, UnknownSpace, WriteError, ReadError, Cancelled };

struct Result {
    Status status = Status::Ok;
    double writeMBs = 0, readMBs = 0, accessMs = 0;
    bool removed = true; // el temporal ya no existe
};

enum class Level { Good, Normal, Warning };
struct Diagnosis { Level level; std::string title, detail; };

// Se llama entre bloques, fuera del tiempo medido. false = cancelar.
using Progress = std::function<bool(int percent, const char *phase)>;

Result run(const Progress &progress);
Diagnosis diagnose(const Result &r);

} // namespace bench
