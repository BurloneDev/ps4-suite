#include "cleaner.h"

#include <ctype.h>

#include "disk_bench.h"
#include "os.h"

namespace cleaner {
namespace {

const std::string kData = "/data";
const std::string kDumps = "/data/sce_coredumps";
const std::string kGoldhen = "/data/GoldHEN";
const std::string kWebkit = "/user/system/webkit";
constexpr int kMaxDepth = 6;
constexpr size_t kMaxItems = 20000;

std::string lower(std::string s) {
    for (char &c : s)
        c = static_cast<char>(tolower(static_cast<unsigned char>(c)));
    return s;
}
bool startsWith(const std::string &s, const std::string &p) { return s.compare(0, p.size(), p) == 0; }
bool endsWith(const std::string &s, const std::string &p) {
    return s.size() >= p.size() && s.compare(s.size() - p.size(), p.size(), p) == 0;
}

// Segundo seguro: aunque una regla de abajo tuviera un error, esto no se toca.
// appcache puede guardar la pagina del jailbreak para usarla sin internet.
bool isProtected(const std::string &low) {
    static const char *const kNever[] = {
        "/../", "/./", "//", "savedata", "/user/app/", "/user/patch/", "/user/addcont/",
        "/user/home/", "/system_data/", "trophy", "license", "appcache", "applicationcache",
        "localstorage", "cookie",
    };
    for (const char *n : kNever)
        if (low.find(n) != std::string::npos)
            return true;
    return endsWith(low, ".ini") || endsWith(low, ".db") || endsWith(low, "/..");
}

// "algo.log" o rotados "algo.log.1".
bool isLogName(const std::string &name) {
    size_t end = name.size();
    while (end > 0 && isdigit(static_cast<unsigned char>(name[end - 1])))
        end--;
    if (end < name.size() && end > 0 && name[end - 1] == '.' && endsWith(name.substr(0, end - 1), ".log"))
        return true;
    return endsWith(name, ".log");
}

bool isDumpName(const std::string &name) {
    for (const char *ext : {".orbisdmp", ".sorbisdmp", ".orbisdmpmanifest", ".orbisstate"})
        if (endsWith(name, ext))
            return true;
    return false;
}

bool hasCacheFolder(const std::string &low) {
    for (const char *dir : {"/cache/", "/diskcache/", "/networkcache/", "/webkitcache/"})
        if (low.find(dir) != std::string::npos)
            return true;
    return false;
}

bool oldEnough(int64_t mtime) { return mtime > 0 && os::wallClock() - mtime >= kMinAgeSeconds; }

void consider(const std::string &path, Scan &out) {
    const Category c = classify(path);
    os::Info i;
    if (c == None || out.items.size() >= kMaxItems || !os::info(path, &i) || i.kind != os::Kind::File)
        return;
    Group &g = out.groups[c];
    if (c != BrowserCache && !oldEnough(i.mtime)) {
        g.recent++;
        return;
    }
    g.files++;
    g.bytes += static_cast<uint64_t>(i.size);
    out.items.push_back({path, i.size, c});
}

void walk(const std::string &dir, int depth, Scan &out) {
    os::Info self;
    if (!os::info(dir, &self) || self.kind != os::Kind::Dir) // un enlace no se sigue
        return;
    std::vector<os::Entry> entries;
    if (!os::list(dir, &entries))
        return;
    for (const os::Entry &e : entries) {
        const std::string path = dir + "/" + e.name;
        os::Kind kind = e.kind;
        if (!e.kindKnown) {
            os::Info i;
            if (!os::info(path, &i))
                continue;
            kind = i.kind;
        }
        if (kind == os::Kind::File)
            consider(path, out);
        else if (kind == os::Kind::Dir && depth > 0)
            walk(path, depth - 1, out);
    }
}

} // namespace

Category classify(const std::string &path) {
    const std::string low = lower(path);
    if (isProtected(low))
        return None;
    const size_t slash = low.rfind('/');
    if (slash == std::string::npos || slash + 1 == low.size())
        return None;
    const std::string name = low.substr(slash + 1);
    if (path == bench::kPath)
        return BrowserCache; // resto de una prueba de disco interrumpida
    if (startsWith(path, kDumps + "/"))
        return isDumpName(name) || isLogName(name) || name == "playgo-status.xml" ? Dumps : None;
    if (path.substr(0, slash) == kData)
        return startsWith(name, "orbiscore-") && isDumpName(name) ? Dumps : None;
    if (startsWith(path, kGoldhen + "/"))
        return isLogName(name) ? GoldhenLogs : None;
    if (startsWith(path, kWebkit + "/"))
        return hasCacheFolder(low) ? BrowserCache : None;
    return None;
}

Scan scan() {
    Scan out;
    walk(kData, 0, out);
    walk(kDumps, 3, out);
    walk(kGoldhen, kMaxDepth, out);
    walk(kWebkit, kMaxDepth, out);
    consider(bench::kPath, out);
    return out;
}

Outcome clean(const Scan &s, const bool (&selected)[kCategories]) {
    Outcome out;
    for (const Item &item : s.items) {
        if (item.category == None || !selected[item.category])
            continue;
        os::Info i;
        const bool safe = classify(item.path) == item.category && os::info(item.path, &i) &&
                          i.kind == os::Kind::File &&
                          (item.category == BrowserCache || oldEnough(i.mtime));
        if (!safe || !os::removeFile(item.path)) {
            out.failed++;
            continue;
        }
        out.files++;
        out.bytes += static_cast<uint64_t>(i.size);
        // Quita la carpeta del volcado solo si quedo vacia.
        if (startsWith(item.path, kDumps + "/")) {
            const std::string dir = item.path.substr(0, item.path.rfind('/'));
            if (dir != kDumps)
                os::removeEmptyDir(dir);
        }
    }
    return out;
}

} // namespace cleaner
