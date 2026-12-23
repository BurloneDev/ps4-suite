#include "files.h"

#include <dirent.h>
#include <orbis/libkernel.h>

namespace files {
namespace {
// Valores de FreeBSD, los que espera el kernel de la consola.
constexpr int kReadOnly = 0, kWriteOnly = 1, kCreate = 0x200, kTruncate = 0x400;
constexpr int kExists = static_cast<int>(0x80020011); // EEXIST

bool readAll(int fd, char *buf, size_t size) {
    while (size > 0) {
        const auto n = static_cast<int64_t>(sceKernelRead(fd, buf, size));
        if (n <= 0)
            return false;
        buf += n;
        size -= static_cast<size_t>(n);
    }
    return true;
}
bool writeAll(int fd, const char *buf, size_t size) {
    while (size > 0) {
        const auto n = static_cast<int64_t>(sceKernelWrite(fd, buf, size));
        if (n <= 0)
            return false;
        buf += n;
        size -= static_cast<size_t>(n);
    }
    return true;
}
} // namespace

bool exists(const std::string &path) {
    const int fd = sceKernelOpen(path.c_str(), kReadOnly, 0);
    if (fd < 0)
        return false;
    sceKernelClose(fd);
    return true;
}

bool read(const std::string &path, std::string *out) {
    const int fd = sceKernelOpen(path.c_str(), kReadOnly, 0);
    if (fd < 0)
        return false;
    const int64_t size = sceKernelLseek(fd, 0, SEEK_END);
    bool ok = size >= 0 && size <= 64 * 1024 * 1024 && sceKernelLseek(fd, 0, SEEK_SET) == 0;
    if (ok) {
        out->assign(static_cast<size_t>(size), '\0');
        ok = readAll(fd, &(*out)[0], out->size());
    }
    sceKernelClose(fd);
    return ok;
}

bool readAt(const std::string &path, int64_t offset, void *buf, size_t size) {
    const int fd = sceKernelOpen(path.c_str(), kReadOnly, 0);
    if (fd < 0)
        return false;
    const bool ok = sceKernelLseek(fd, offset, SEEK_SET) == offset &&
                    readAll(fd, static_cast<char *>(buf), size);
    sceKernelClose(fd);
    return ok;
}

bool list(const std::string &dir, std::vector<std::string> *names) {
    DIR *d = opendir(dir.c_str());
    if (!d)
        return false;
    names->clear();
    while (const dirent *e = readdir(d)) {
        const std::string n = e->d_name;
        if (!n.empty() && n != "." && n != "..")
            names->push_back(n);
    }
    closedir(d);
    return true;
}

bool makeDir(const std::string &path) {
    const int rc = sceKernelMkdir(path.c_str(), 0777);
    return rc >= 0 || rc == kExists || exists(path);
}

bool writeAtomic(const std::string &path, const std::string &data) {
    const std::string tmp = path + ".tmp";
    const int fd = sceKernelOpen(tmp.c_str(), kWriteOnly | kCreate | kTruncate, 0777);
    if (fd < 0)
        return false;
    bool ok = writeAll(fd, data.data(), data.size()) && sceKernelFsync(fd) >= 0;
    ok = sceKernelClose(fd) >= 0 && ok;
    // El plugin corre con los permisos del juego: debe poder leer el archivo.
    ok = ok && sceKernelChmod(tmp.c_str(), 0777) >= 0 &&
         sceKernelRename(tmp.c_str(), path.c_str()) >= 0;
    if (!ok)
        sceKernelUnlink(tmp.c_str());
    return ok;
}

bool writeExternal(const std::string &path, const std::string &data) {
    const std::string tmp = path + ".tmp";
    const int fd = sceKernelOpen(tmp.c_str(), kWriteOnly | kCreate | kTruncate, 0777);
    if (fd < 0)
        return false;
    bool ok = writeAll(fd, data.data(), data.size()) && sceKernelFsync(fd) >= 0;
    ok = sceKernelClose(fd) >= 0 && ok;
    std::string back;
    ok = ok && read(tmp, &back) && back == data;
    if (ok && exists(path))
        ok = sceKernelUnlink(path.c_str()) >= 0;
    else if (!ok)
        sceKernelUnlink(tmp.c_str());
    return ok && sceKernelRename(tmp.c_str(), path.c_str()) >= 0;
}

} // namespace files
