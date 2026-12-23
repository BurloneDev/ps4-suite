#include "fan_control.h"

#include <string.h>

namespace fan {
namespace {

// Una tabla con un umbral absurdo indica que el formato no es el esperado en
// este firmware: en ese caso no se escribe nada.
constexpr int kPlausibleMin = 40;
constexpr int kPlausibleMax = 95;

bool plausible(const Table &t) {
    return t.target() >= kPlausibleMin && t.target() <= kPlausibleMax;
}

bool statusOk(const uint8_t *buf) {
    return buf[kStatusOffset] == 0 && buf[kStatusOffset + 1] == 0;
}

bool validTemperature(int c) { return c > 0 && c < 150; }

} // namespace

Result Controller::open() {
    if (fd_ < 0) {
        const int fd = backend_.open("/dev/icc_fan");
        if (fd < 0) {
            lastError_ = fd;
            return Result::NotOpen;
        }
        fd_ = fd;
    }
    if (hasInitial_)
        return Result::Ok;
    const Result r = readTable(&initial_);
    if (r != Result::Ok)
        return r;
    if (!plausible(initial_))
        return Result::ImplausibleTable;
    hasInitial_ = true;
    return Result::Ok;
}

void Controller::close() {
    if (fd_ >= 0)
        backend_.close(fd_);
    fd_ = -1;
}

Result Controller::readTable(Table *out) {
    if (fd_ < 0)
        return Result::NotOpen;
    Table t = {};
    if (backend_.ioctl(fd_, kIoctlGetTable, t.bytes) != 0) {
        lastError_ = backend_.lastError();
        return Result::ReadFailed;
    }
    if (!statusOk(t.bytes)) {
        lastError_ = t.bytes[0] | (t.bytes[1] << 8);
        return Result::ReadFailed;
    }
    *out = t;
    return Result::Ok;
}

Result Controller::setTarget(int celsius) {
    if (celsius < kMinTarget || celsius > kMaxTarget)
        return Result::OutOfRange;
    if (fd_ < 0)
        return Result::NotOpen;
    if (!hasInitial_)
        return Result::ImplausibleTable;
    // Leer, cambiar solo los grados y escribir: el resto de la tabla son
    // parametros de regulacion propios de cada modelo.
    Table t;
    const Result r = readTable(&t);
    if (r != Result::Ok)
        return r;
    if (!plausible(t))
        return Result::ImplausibleTable;
    t.bytes[kTargetOffset] = static_cast<uint8_t>(celsius);
    return writeAndVerify(t);
}

Result Controller::restoreInitial() {
    if (fd_ < 0)
        return Result::NotOpen;
    if (!hasInitial_)
        return Result::ImplausibleTable;
    return writeAndVerify(initial_);
}

Result Controller::writeAndVerify(const Table &table) {
    Table t = table;
    t.bytes[kStatusOffset] = t.bytes[kStatusOffset + 1] = 0;
    t.bytes[kZoneOffset] = 0;
    if (backend_.ioctl(fd_, kIoctlSetTable, t.bytes) != 0) {
        lastError_ = backend_.lastError();
        return Result::WriteFailed;
    }
    if (!statusOk(t.bytes)) {
        lastError_ = t.bytes[0] | (t.bytes[1] << 8);
        return Result::WriteFailed;
    }
    Table back;
    const Result r = readTable(&back);
    if (r != Result::Ok)
        return r;
    // Bytes 4-7: el umbral completo, con su fraccion.
    if (memcmp(back.bytes + 4, table.bytes + 4, 4) != 0)
        return Result::VerifyFailed;
    return Result::Ok;
}

bool Controller::readTemperature(int *celsius) {
    int t = 0;
    if (backend_.cpuTemperature(&t) == 0 && validTemperature(t)) {
        *celsius = t;
        return true;
    }
    if (fd_ < 0)
        return false;
    uint8_t buf[kTempSize] = {};
    if (backend_.ioctl(fd_, kIoctlGetTemp, buf) != 0 || !statusOk(buf))
        return false;
    const int raw = buf[kTempOffset] | (buf[kTempOffset + 1] << 8);
    t = raw > 200 ? raw / 256 : raw; // punto fijo 8.8 o grados enteros
    if (!validTemperature(t))
        return false;
    *celsius = t;
    return true;
}

const char *describe(Result result) {
    switch (result) {
    case Result::Ok: return "Correcto";
    case Result::NotOpen: return "No se pudo abrir /dev/icc_fan";
    case Result::OutOfRange: return "Valor fuera de 60-79 °C: bloqueado";
    case Result::ReadFailed: return "No se pudo leer el ajuste actual";
    case Result::ImplausibleTable: return "Datos inesperados: no se escribe nada";
    case Result::WriteFailed: return "El controlador rechazó el cambio";
    case Result::VerifyFailed: return "El valor releído no coincide";
    }
    return "Error desconocido";
}

} // namespace fan
