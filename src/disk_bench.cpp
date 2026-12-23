#include "disk_bench.h"

#include <vector>

#include "os.h"

namespace bench {

const std::string kPath = "/user/temp_bench.bin";

namespace {

constexpr size_t kBlock = 4 * 1024 * 1024;
constexpr int kBlocks = static_cast<int>(kFileBytes / kBlock);
constexpr int kReportEvery = 16;                  // bloques entre avisos: 64 MB
constexpr size_t kSmall = 16 * 1024, kAlign = 16 * 1024;
constexpr int kRandomReads = 200;
constexpr double kMB = 1024.0 * 1024.0;

uint64_t nextRandom(uint64_t &x) {
    x ^= x << 13;
    x ^= x >> 7;
    x ^= x << 17;
    return x;
}

// Cierra siempre el archivo al salir.
struct File {
    int fd;
    ~File() { close(); }
    bool close() {
        const bool ok = fd >= 0 && os::close(fd);
        fd = -1;
        return ok;
    }
};

double mbs(uint64_t us) { return us ? kFileBytes / kMB / (us / 1e6) : 0; }

Status writePhase(uint8_t *buf, const Progress &progress, double *out) {
    File f{os::openWrite(kPath, true)};
    if (f.fd < 0)
        f.fd = os::openWrite(kPath, false);
    if (f.fd < 0)
        return Status::WriteError;
    uint64_t us = 0;
    for (int i = 0; i < kBlocks; i++) {
        if (i % kReportEvery == 0 && !progress(i * 50 / kBlocks, "Midiendo escritura…"))
            return Status::Cancelled;
        buf[0] = static_cast<uint8_t>(i);
        const uint64_t t = os::uptimeUs();
        if (os::write(f.fd, buf, kBlock) != static_cast<int64_t>(kBlock))
            return Status::WriteError;
        us += os::uptimeUs() - t;
    }
    const uint64_t t = os::uptimeUs(); // lo pendiente en RAM tambien cuenta
    const bool ok = os::sync(f.fd);
    us += os::uptimeUs() - t;
    *out = mbs(us);
    return f.close() && ok ? Status::Ok : Status::WriteError;
}

Status readPhase(uint8_t *buf, const Progress &progress, Result *r) {
    File f{os::openRead(kPath, true)};
    if (f.fd < 0)
        f.fd = os::openRead(kPath, false);
    if (f.fd < 0)
        return Status::ReadError;
    uint64_t us = 0;
    for (int i = 0; i < kBlocks; i++) {
        if (i % kReportEvery == 0 && !progress(50 + i * 40 / kBlocks, "Midiendo lectura…"))
            return Status::Cancelled;
        const uint64_t t = os::uptimeUs();
        if (os::read(f.fd, buf, kBlock) != static_cast<int64_t>(kBlock))
            return Status::ReadError;
        us += os::uptimeUs() - t;
    }
    r->readMBs = mbs(us);

    if (!progress(90, "Midiendo tiempo de acceso…"))
        return Status::Cancelled;
    uint64_t seed = 0x9E3779B97F4A7C15ull;
    us = 0;
    for (int i = 0; i < kRandomReads; i++) {
        const auto offset = static_cast<int64_t>(nextRandom(seed) % (kFileBytes / kSmall) * kSmall);
        const uint64_t t = os::uptimeUs();
        if (!os::seek(f.fd, offset) || os::read(f.fd, buf, kSmall) != static_cast<int64_t>(kSmall))
            return Status::ReadError;
        us += os::uptimeUs() - t;
    }
    r->accessMs = us / 1000.0 / kRandomReads;
    return Status::Ok;
}

} // namespace

Result run(const Progress &progress) {
    Result r;
    os::Space space;
    std::string why;
    if (!os::userSpace(&space, &why)) {
        r.status = Status::UnknownSpace;
        return r;
    }
    if (space.available < kFileBytes + kReserveBytes) {
        r.status = Status::NoSpace;
        return r;
    }
    std::vector<uint8_t> memory(kBlock + kAlign);
    uint8_t *buf = memory.data() + (kAlign - reinterpret_cast<uintptr_t>(memory.data()) % kAlign);
    uint64_t seed = 0x2545F4914F6CDD1Dull; // datos que un SSD no puede comprimir
    for (size_t i = 0; i < kBlock; i += 8)
        *reinterpret_cast<uint64_t *>(buf + i) = nextRandom(seed);

    r.status = writePhase(buf, progress, &r.writeMBs);
    if (r.status == Status::Ok)
        r.status = readPhase(buf, progress, &r);
    os::Info i;
    r.removed = os::removeFile(kPath) || !os::info(kPath, &i);
    return r;
}

Diagnosis diagnose(const Result &r) {
    // El SATA III de la consola no pasa de unos 570 MB/s: por encima, los datos
    // salieron de la RAM.
    if (r.readMBs > 580)
        return {Level::Warning, "Resultado no concluyente",
                "La lectura es más rápida de lo que permite el puerto SATA: los datos salieron de la "
                "memoria, no del disco. Fíjate solo en la escritura."};
    if (r.accessMs < 1.5) {
        if (r.readMBs >= 150 && r.writeMBs >= 100)
            return {Level::Good, "SSD óptimo",
                    "Responde como un SSD y a buena velocidad. El disco no debería causar tirones."};
        return {Level::Warning, "SSD lento",
                "Responde como un SSD, pero transfiere poco. Puede estar casi lleno o conectado con un "
                "adaptador lento."};
    }
    if (r.readMBs >= 60 && r.writeMBs >= 50)
        return {Level::Normal, "HDD estándar",
                "Velocidad normal para un disco mecánico. Un SSD reduciría los tiempos de carga y los "
                "tirones por disco."};
    return {Level::Warning, "HDD lento",
            "Por debajo de lo normal. Libera espacio y repite la prueba sin descargas activas. Si sigue "
            "igual, el disco puede estar desgastado."};
}

} // namespace bench
