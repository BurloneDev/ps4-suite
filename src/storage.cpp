#include "storage.h"

#include <algorithm>
#include <map>
#include "game_scanner.h"
#include "os.h"
#include "patch_manager.h"

namespace storage {
namespace {

uint64_t folderSize(const std::string &dir, int depth) {
    uint64_t bytes = 0;
    std::vector<os::Entry> entries;
    if (!os::list(dir, &entries))
        return 0;
    for (const os::Entry &e : entries) {
        const std::string path = dir + "/" + e.name;
        os::Info info;
        if (e.kindKnown && e.kind == os::Kind::Dir)
            bytes += depth > 0 ? folderSize(path, depth - 1) : 0;
        else if (os::info(path, &info) && info.kind == os::Kind::File)
            bytes += static_cast<uint64_t>(info.size);
    }
    return bytes;
}

} // namespace

void load(State &s) {
    std::map<std::string, Usage> found;
    for (const std::string root : {"", "/mnt/ext0", "/mnt/ext1"}) {
        const struct { const char *folder; uint64_t Usage::*part; } kParts[] = {
            {"/user/app", &Usage::app}, {"/user/patch", &Usage::patch}, {"/user/addcont", &Usage::extra}};
        for (const auto &p : kParts) {
            std::vector<os::Entry> entries;
            os::list(root + p.folder, &entries);
            for (const os::Entry &e : entries) {
                if (!patches::isTitleId(e.name))
                    continue;
                Usage &u = found[e.name];
                u.*p.part += folderSize(root + p.folder + "/" + e.name, 2);
                if (u.title.empty())
                    u.title = gameTitle(root, e.name);
            }
        }
    }
    s.items.clear();
    s.total = 0;
    for (auto &f : found) {
        if (!f.second.total())
            continue;
        f.second.id = f.first;
        if (f.second.title.empty())
            f.second.title = f.first;
        s.total += f.second.total();
        s.items.push_back(f.second);
    }
    std::sort(s.items.begin(), s.items.end(), [](const Usage &a, const Usage &b) {
        return a.total() != b.total() ? a.total() > b.total() : a.id < b.id;
    });
    s.row = 0;
    s.loaded = true;
}

void move(State &s, int step) {
    const int count = static_cast<int>(s.items.size());
    if (count)
        s.row = (s.row + step + count) % count;
}

} // namespace storage
