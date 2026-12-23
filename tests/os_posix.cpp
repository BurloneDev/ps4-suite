// Version de PC de os.h: todo cuelga de una carpeta de prueba.
#include "os.h"
#include <chrono>
#include <dirent.h>
#include <fcntl.h>
#include <map>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

extern std::string g_root; // files_posix.cpp
os::Space g_space = {100ull << 30, 60ull << 30, 40ull << 30};
std::map<std::string, uint64_t> g_sysctl;
int g_failWriteAfter = -1; // escrituras correctas antes de fallar
bool g_failRemove = false;

namespace os {
bool info(const std::string &p, Info *out) {
    struct stat st;
    if (lstat((g_root + p).c_str(), &st) != 0 || S_ISLNK(st.st_mode)) return false;
    out->kind = S_ISREG(st.st_mode) ? Kind::File : S_ISDIR(st.st_mode) ? Kind::Dir : Kind::Other;
    out->size = st.st_size;
    out->mtime = st.st_mtime;
    return true;
}
bool list(const std::string &p, std::vector<Entry> *out) {
    DIR *d = opendir((g_root + p).c_str());
    if (!d) return false;
    while (dirent *e = readdir(d)) {
        const std::string n = e->d_name;
        if (n != "." && n != "..")
            out->push_back({n, e->d_type == DT_REG ? Kind::File : e->d_type == DT_DIR ? Kind::Dir : Kind::Other, e->d_type != DT_UNKNOWN});
    }
    closedir(d);
    return true;
}
bool removeFile(const std::string &p) { return !g_failRemove && unlink((g_root + p).c_str()) == 0; }
bool removeEmptyDir(const std::string &p) { return rmdir((g_root + p).c_str()) == 0; }
int openRead(const std::string &p, bool) { return ::open((g_root + p).c_str(), O_RDONLY); }
int openWrite(const std::string &p, bool) { return ::open((g_root + p).c_str(), O_WRONLY | O_CREAT | O_TRUNC, 0666); }
int64_t read(int fd, void *b, size_t n) { return ::read(fd, b, n); }
int64_t write(int fd, const void *b, size_t n) {
    if (g_failWriteAfter == 0) return -1;
    if (g_failWriteAfter > 0) g_failWriteAfter--;
    return ::write(fd, b, n);
}
bool seek(int fd, int64_t o) { return lseek(fd, o, SEEK_SET) == o; }
bool sync(int fd) { return fsync(fd) == 0; }
bool close(int fd) { return ::close(fd) == 0; }
uint64_t g_freePages = 0, g_appTotal = 0, g_appFree = 0;
bool userSpace(Space *out, std::string *why) { *out = g_space; *why = "statfs 2"; return g_space.total != 0; }
std::map<std::string, os::Space> g_mounts;
std::string g_ip;
bool mountSpace(const std::string &p, Space *out) {
    if (!g_mounts.count(p)) return false;
    *out = g_mounts[p];
    return true;
}
std::string modelName() { return "CUH-2215B"; }
std::string firmware() { return "14.02"; }
std::string localIp() { return g_ip; }
bool freePages(uint64_t *out) { *out = g_freePages; return g_freePages != 0; }
bool appMemory(uint64_t *t, uint64_t *f) { *t = g_appTotal; *f = g_appFree; return g_appTotal != 0; }
bool sysctlNumber(const char *name, uint64_t *out, int *error) {
    auto it = g_sysctl.find(name);
    *error = it == g_sysctl.end() ? 2 : 0;
    if (*error) return false;
    *out = it->second;
    return true;
}
uint64_t uptimeUs() {
    return std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
}
int64_t wallClock() { return time(nullptr); }
} // namespace os
