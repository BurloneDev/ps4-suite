// Lecturas en tiempo real: disco, memoria y tiempo encendida.
#pragma once
#include <stdint.h>
#include <string>

namespace monitor {

constexpr int kMinFreePercent = 15;

struct Snapshot {
    bool diskOk = false, memoryOk = false;
    uint64_t diskTotal = 0, diskUsed = 0, diskFree = 0;
    uint64_t memTotal = 0, memFree = 0; // libre incluye las paginas inactivas
    bool memoryIsAppPool = false; // solo se pudo leer la parte para juegos y apps
    uint64_t uptimeSeconds = 0;
    std::string diskError, memoryError;

    int diskFreePercent() const;
    bool lowDisk() const { return diskOk && diskFree * 100 < diskTotal * kMinFreePercent; }
    uint64_t memUsed() const { return memTotal - memFree; }
};

Snapshot read();

std::string formatBytes(uint64_t bytes);     // "12,3 GB"
std::string formatUptime(uint64_t seconds);  // "1 d 02:03:04"
std::string formatDecimal(double value, int decimals);

} // namespace monitor
