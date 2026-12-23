// Acceso al controlador termico de la PS4 (/dev/icc_fan).
#pragma once
#include <stddef.h>
#include <stdint.h>

namespace fan {

// Limites estrictos: nada fuera de este rango llega nunca al controlador.
constexpr int kMinTarget = 60;
constexpr int kMaxTarget = 79;

// El ioctl transfiere siempre 28 bytes. Un buffer mas corto haria que el
// kernel leyera o escribiera memoria ajena, asi que se usa la tabla completa.
constexpr size_t kTableSize = 28;
constexpr size_t kStatusOffset = 0;   // u16: 0 = aceptado
constexpr size_t kZoneOffset = 2;     // 0 = zona del APU
constexpr size_t kTargetOffset = 5;   // grados enteros del umbral

constexpr unsigned long kIoctlSetTable = 0xC01C8F07UL;
constexpr unsigned long kIoctlGetTable = 0xC01C8F08UL;
constexpr unsigned long kIoctlGetTemp = 0xC0148F09UL;
constexpr size_t kTempSize = 20;
constexpr size_t kTempOffset = 16;

enum class Result {
    Ok,
    NotOpen,
    OutOfRange,
    ReadFailed,
    ImplausibleTable,
    WriteFailed,
    VerifyFailed,
};

struct Table {
    uint8_t bytes[kTableSize];
    int target() const { return bytes[kTargetOffset]; }
};

// Llamadas al sistema, sustituibles en las pruebas de PC.
struct Backend {
    int (*open)(const char *path);                          // fd, o < 0
    int (*ioctl)(int fd, unsigned long request, void *arg); // 0, o < 0
    void (*close)(int fd);
    int (*lastError)();                                     // errno
    int (*cpuTemperature)(int *celsius);                    // 0 = ok
};

class Controller {
public:
    explicit Controller(const Backend &backend) : backend_(backend) {}

    // Abre el dispositivo y guarda la tabla inicial para poder restaurarla.
    Result open();
    void close();
    bool isOpen() const { return fd_ >= 0; }

    Result readTable(Table *out);
    Result setTarget(int celsius);   // valida, escribe y relee
    Result restoreInitial();         // reescribe la tabla leida al abrir

    bool hasInitial() const { return hasInitial_; }
    const Table &initial() const { return initial_; }

    // Prueba primero la funcion del sistema y despues /dev/icc_fan.
    bool readTemperature(int *celsius);

    int lastError() const { return lastError_; }

private:
    Result writeAndVerify(const Table &table);

    Backend backend_;
    int fd_ = -1;
    int lastError_ = 0;
    bool hasInitial_ = false;
    Table initial_ = {};
};

const char *describe(Result result);

} // namespace fan
