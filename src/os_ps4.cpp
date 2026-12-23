#include "os.h"

#include <dirent.h>
#include <orbis/libkernel.h>
#include <stdio.h>
#include <string.h>

// En las cabeceras de OpenOrbis estas dos no tienen los argumentos correctos.
extern "C" int kernelClock(int id, timespec *out) __asm__("sceKernelClockGettime");
extern "C" int availableDirect(int64_t from, int64_t to, size_t align, int64_t *start,
                               size_t *size) __asm__("sceKernelAvailableDirectMemorySize");

// Llamada directa al kernel. Devuelve el resultado, o -errno si falla.
// libkernel no exporta statfs, y la version de OpenOrbis fallo en la consola.
extern "C" long kernelCall(long number, long a, long b, long c, long d, long e, long f);
__asm__(".text\n"
        ".globl kernelCall\n"
        "kernelCall:\n"
        "  movq %rdi, %rax\n"
        "  movq %rsi, %rdi\n"
        "  movq %rdx, %rsi\n"
        "  movq %rcx, %rdx\n"
        "  movq %r8, %r10\n"
        "  movq %r9, %r8\n"
        "  movq 8(%rsp), %r9\n"
        "  syscall\n"
        "  jae 1f\n"
        "  negq %rax\n"
        "1: retq\n");

namespace os {
namespace {

// Valores de FreeBSD, los que espera el kernel de la consola.
constexpr int kReadOnly = 0, kWriteOnly = 1, kNonBlock = 0x4, kNoFollow = 0x100, kCreate = 0x200,
              kTruncate = 0x400, kDirect = 0x10000;
constexpr int kClockMonotonic = 4;
constexpr unsigned kTypeMask = 0170000, kTypeDir = 0040000, kTypeFile = 0100000;

// struct stat de FreeBSD 9. La de OpenOrbis v0.5.4 usa un st_ino de 64 bits y
// desplaza todos los campos siguientes.
struct KernelStat {
    uint32_t dev, ino;
    uint16_t mode, nlink;
    uint32_t uid, gid, rdev;
    int64_t atime[2], mtime[2], ctime[2];
    int64_t size, blocks;
    uint32_t blksize, flags, gen, spare;
    int64_t birthtime[2];
    uint8_t margin[64];
};
// struct statfs de FreeBSD 9: 472 bytes.
struct KernelStatfs {
    uint32_t version, type;
    uint64_t flags, bsize, iosize, blocks, bfree;
    int64_t bavail;
    uint8_t other[328];
    char mountedOn[88];
};
static_assert(sizeof(KernelStatfs) == 472 && offsetof(KernelStatfs, mountedOn) == 384, "statfs de FreeBSD 9");
constexpr uint32_t kStatfsVersion = 0x20030518;
constexpr long kSysSysctl = 202, kSysGetfsstat = 395, kSysStatfs = 396, kSysFstatfs = 397;
constexpr long kSysGetsockname = 32, kSysClose = 6, kSysSocket = 97, kSysConnect = 98;
constexpr int kInternet = 2, kDatagram = 2;
constexpr int kMaxMounts = 64, kNoWait = 2;

template <typename T> long arg(T *p) { return reinterpret_cast<long>(p); }

bool toSpace(const KernelStatfs &s, Space *out) {
    if (s.version != kStatfsVersion || s.bsize < 512 || s.bsize > (1u << 24) || !s.blocks ||
        s.bfree > s.blocks)
        return false;
    out->used = (s.blocks - s.bfree) * s.bsize;
    out->available = s.bavail > 0 ? static_cast<uint64_t>(s.bavail) * s.bsize : 0;
    out->total = out->used + out->available; // sin la reserva del sistema de archivos
    return true;
}

// 0 si va bien, o el errno.
int sysctlByName(const char *name, void *out, size_t *size) {
    int query[2] = {0, 3}, mib[24]; // 0.3 traduce el nombre a numeros
    size_t mibBytes = sizeof mib;
    long rc = kernelCall(kSysSysctl, arg(query), 2, arg(mib), arg(&mibBytes), arg(name),
                         static_cast<long>(strlen(name)));
    if (rc >= 0)
        rc = kernelCall(kSysSysctl, arg(mib), static_cast<long>(mibBytes / sizeof(int)), arg(out),
                        arg(size), 0, 0);
    return rc < 0 ? static_cast<int>(-rc) : 0;
}

static_assert(offsetof(KernelStat, mtime) == 40 && offsetof(KernelStat, size) == 72, "stat de FreeBSD 9");

} // namespace

bool info(const std::string &path, Info *out) {
    const int fd = sceKernelOpen(path.c_str(), kReadOnly | kNoFollow | kNonBlock, 0);
    if (fd < 0)
        return false;
    KernelStat st = {};
    bool ok = sceKernelFstat(fd, reinterpret_cast<OrbisKernelStat *>(&st)) >= 0;
    const unsigned type = st.mode & kTypeMask;
    out->kind = type == kTypeFile ? Kind::File : type == kTypeDir ? Kind::Dir : Kind::Other;
    out->size = st.size;
    out->mtime = st.mtime[0];
    // Si la estructura no fuera la esperada, el tamaño no coincidiria y el
    // archivo se trata como ilegible: nunca se borra.
    if (ok && out->kind == Kind::File)
        ok = static_cast<int64_t>(sceKernelLseek(fd, 0, SEEK_END)) == st.size;
    sceKernelClose(fd);
    return ok;
}

bool list(const std::string &dir, std::vector<Entry> *out) {
    DIR *d = opendir(dir.c_str());
    if (!d)
        return false;
    out->clear();
    while (const dirent *e = readdir(d)) {
        const std::string n = e->d_name;
        if (n.empty() || n == "." || n == "..")
            continue;
        const Kind kind = e->d_type == 8 ? Kind::File : e->d_type == 4 ? Kind::Dir : Kind::Other;
        out->push_back({n, kind, e->d_type != 0});
    }
    closedir(d);
    return true;
}

bool removeFile(const std::string &path) { return sceKernelUnlink(path.c_str()) >= 0; }
bool removeEmptyDir(const std::string &path) { return sceKernelRmdir(path.c_str()) >= 0; }

int openRead(const std::string &path, bool direct) {
    return sceKernelOpen(path.c_str(), kReadOnly | (direct ? kDirect : 0), 0);
}
int openWrite(const std::string &path, bool direct) {
    return sceKernelOpen(path.c_str(),
                         kWriteOnly | kCreate | kTruncate | kNoFollow | (direct ? kDirect : 0), 0666);
}
int64_t read(int fd, void *buf, size_t size) { return static_cast<int64_t>(sceKernelRead(fd, buf, size)); }
int64_t write(int fd, const void *buf, size_t size) {
    return static_cast<int64_t>(sceKernelWrite(fd, buf, size));
}
bool seek(int fd, int64_t offset) {
    return static_cast<int64_t>(sceKernelLseek(fd, offset, SEEK_SET)) == offset;
}
bool sync(int fd) { return sceKernelFsync(fd) >= 0; }
bool close(int fd) { return sceKernelClose(fd) >= 0; }

bool userSpace(Space *out, std::string *why) {
    static union { KernelStatfs s; uint8_t margin[4096]; } one;
    static KernelStatfs all[kMaxMounts];
    auto failed = [&](const char *step, long rc) {
        *why += std::string(why->empty() ? "" : ", ") + step + " " +
                (rc < 0 ? std::to_string(-rc) : "formato");
    };
    why->clear();

    memset(&one, 0, sizeof one);
    long rc = kernelCall(kSysStatfs, arg("/user"), arg(&one), 0, 0, 0, 0);
    if (rc >= 0 && toSpace(one.s, out))
        return true;
    failed("Código statfs", rc);

    const int fd = sceKernelOpen("/user", kReadOnly, 0);
    if (fd >= 0) {
        memset(&one, 0, sizeof one);
        rc = kernelCall(kSysFstatfs, fd, arg(&one), 0, 0, 0, 0);
        sceKernelClose(fd);
        if (rc >= 0 && toSpace(one.s, out))
            return true;
        failed("fstatfs", rc);
    } else {
        failed("open", -static_cast<long>(fd & 0xFFFF));
    }

    memset(all, 0, sizeof all);
    rc = kernelCall(kSysGetfsstat, arg(all), sizeof all, kNoWait, 0, 0, 0);
    for (long i = 0; i < rc && i < kMaxMounts; i++)
        if (strcmp(all[i].mountedOn, "/user") == 0 && toSpace(all[i], out))
            return true;
    failed("mounts", rc);
    return false;
}

bool mountSpace(const std::string &path, Space *out) {
    static union { KernelStatfs s; uint8_t margin[4096]; } one;
    memset(&one, 0, sizeof one);
    if (kernelCall(kSysStatfs, arg(path.c_str()), arg(&one), 0, 0, 0, 0) < 0)
        return false;
    // Sin USB, la carpeta pertenece al disco del sistema.
    one.s.mountedOn[sizeof one.s.mountedOn - 1] = '\0';
    return strstr(one.s.mountedOn, "usb") && toSpace(one.s, out);
}

std::string modelName() {
    // No esta en las cabeceras ni en las librerias de OpenOrbis: se busca al
    // vuelo, para que la app abra igual si este firmware no la tiene.
    for (const int module : {0x2001, 0x1}) {
        void *found = nullptr;
        if (sceKernelDlsym(module, "sceKernelGetHwModelName", &found) != 0 || !found)
            continue;
        static char name[1024];
        if (reinterpret_cast<int (*)(char *)>(found)(name) == 0 && name[0])
            return std::string(name, strnlen(name, 40));
    }
    return sceKernelIsNeoMode() == 1 ? "PS4 Pro" : "PS4 o PS4 Slim";
}

std::string firmware() {
    OrbisKernelSwVersion v = {};
    v.Size = sizeof v;
    if (sceKernelGetSystemSwVersion(&v) != 0 || !v.Version)
        return "";
    char text[16];
    snprintf(text, sizeof text, "%x.%02x", v.Version >> 24, (v.Version >> 16) & 0xFF);
    return text;
}

std::string localIp() {
    struct Address { uint8_t size, family, port[2], ip[4], zero[8]; };
    const long fd = kernelCall(kSysSocket, kInternet, kDatagram, 0, 0, 0, 0);
    if (fd < 0)
        return "";
    // Conectar un socket UDP solo elige la interfaz de salida; no envia datos.
    const Address remote = {sizeof(Address), kInternet, {0, 53}, {192, 0, 2, 1}, {}};
    Address local = {};
    int size = sizeof local;
    const bool ok = kernelCall(kSysConnect, fd, arg(&remote), sizeof remote, 0, 0, 0) >= 0 &&
                    kernelCall(kSysGetsockname, fd, arg(&local), arg(&size), 0, 0, 0) >= 0 && local.ip[0];
    kernelCall(kSysClose, fd, 0, 0, 0, 0, 0);
    if (!ok)
        return "";
    char text[20];
    snprintf(text, sizeof text, "%u.%u.%u.%u", local.ip[0], local.ip[1], local.ip[2], local.ip[3]);
    return text;
}

bool sysctlNumber(const char *name, uint64_t *out, int *error) {
    uint64_t v = 0; // los de 32 bits llenan la mitad baja
    size_t size = sizeof v;
    *error = sysctlByName(name, &v, &size);
    if (*error || (size != 4 && size != 8))
        return false;
    *out = v;
    return true;
}

bool freePages(uint64_t *out) {
    // struct vmtotal: cinco int16 y nueve int32; t_free es el ultimo.
    struct { int16_t counts[6]; int32_t pages[9]; uint8_t margin[64]; } total = {};
    size_t size = sizeof total;
    if (sysctlByName("vm.vmtotal", &total, &size) != 0 || size != 48 || total.pages[8] <= 0)
        return false;
    *out = static_cast<uint64_t>(total.pages[8]);
    return true;
}

bool appMemory(uint64_t *total, uint64_t *available) {
    const size_t all = sceKernelGetDirectMemorySize();
    int64_t start = 0;
    size_t largest = 0; // mayor bloque libre
    if (!all || availableDirect(0, static_cast<int64_t>(all), 0, &start, &largest) != 0)
        return false;
    *total = all;
    *available = largest;
    return true;
}

uint64_t uptimeUs() {
    timespec t = {};
    kernelClock(kClockMonotonic, &t);
    return static_cast<uint64_t>(t.tv_sec) * 1000000 + static_cast<uint64_t>(t.tv_nsec) / 1000;
}

int64_t wallClock() {
    OrbisKernelTimeval t = {};
    sceKernelGettimeofday(&t);
    return t.tv_sec;
}

} // namespace os
