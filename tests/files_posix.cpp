// Version de PC de files.h: todo cuelga de una carpeta de prueba.
#include "files.h"
#include <dirent.h>
#include <fcntl.h>
#include <fstream>
#include <sstream>
#include <stdio.h>
#include <sys/stat.h>
#include <unistd.h>

std::string g_root;
bool g_failWrites = false;

namespace files {
bool exists(const std::string &p) { return access((g_root + p).c_str(), F_OK) == 0; }
bool read(const std::string &p, std::string *out) {
    std::ifstream f(g_root + p, std::ios::binary);
    if (!f) return false;
    std::stringstream s; s << f.rdbuf(); *out = s.str();
    return true;
}
bool readAt(const std::string &p, int64_t off, void *buf, size_t n) {
    std::ifstream f(g_root + p, std::ios::binary);
    return f && f.seekg(off) && f.read(static_cast<char *>(buf), n);
}
bool list(const std::string &p, std::vector<std::string> *names) {
    DIR *d = opendir((g_root + p).c_str());
    if (!d) return false;
    names->clear();
    while (dirent *e = readdir(d)) {
        std::string n = e->d_name;
        if (n != "." && n != "..") names->push_back(n);
    }
    closedir(d);
    return true;
}
bool makeDir(const std::string &p) { return mkdir((g_root + p).c_str(), 0777) == 0 || exists(p); }
bool writeAtomic(const std::string &p, const std::string &data) {
    if (g_failWrites) return false;
    const std::string tmp = g_root + p + ".tmp";
    { std::ofstream f(tmp, std::ios::binary); if (!(f << data)) return false; }
    return rename(tmp.c_str(), (g_root + p).c_str()) == 0;
}
bool writeExternal(const std::string &p, const std::string &data) { return writeAtomic(p, data); }
} // namespace files
