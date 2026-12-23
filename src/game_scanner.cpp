#include "game_scanner.h"

#include <algorithm>
#include <set>
#include "files.h"
#include "sfo_parser.h"

namespace {

// La version que ve GoldHEN es la de la actualizacion instalada, si la hay.
bool readInfo(const std::string &root, const std::string &id, sfo::Info *info) {
    const std::string patch = root + "/user/patch/" + id + "/patch.pkg";
    sfo::Info base;
    const bool hasBase = sfo::readFromPkg(root + "/user/app/" + id + "/app.pkg", &base);
    if (files::exists(patch)) {
        if (sfo::readFromPkg(patch, info)) {
            if (hasBase && !base.title.empty())
                info->title = base.title;
            return true;
        }
    } else if (hasBase) {
        *info = base;
        return true;
    }
    return sfo::readFromFile("/system_data/priv/appmeta/" + id + "/param.sfo", info);
}

void attachPatches(Game *g) {
    patches::installBundled(g->id, g->version);
    std::vector<patches::Patch> all;
    if (!patches::load(g->id, &all))
        return;
    std::set<std::string> others;
    for (const patches::Patch &p : all) {
        if (patches::versionMatches(p.version, g->version))
            g->patches.push_back(p);
        else
            others.insert(p.version);
    }
    if (g->patches.empty())
        for (const std::string &v : others)
            g->otherVersions += (g->otherVersions.empty() ? "" : ", ") + v;
    std::stable_sort(g->patches.begin(), g->patches.end(),
                     [](const patches::Patch &a, const patches::Patch &b) {
                         return a.highlighted * 2 + (a.fps != 0) > b.highlighted * 2 + (b.fps != 0);
                     });
}

int rank(const Game &g) {
    if (g.patches.empty())
        return g.otherVersions.empty() ? 3 : 2;
    return g.patches[0].fps ? 0 : 1;
}

} // namespace

bool Game::anyEnabled() const {
    for (const patches::Patch &p : patches)
        if (p.enabled)
            return true;
    return false;
}

std::vector<Game> scanGames() {
    std::vector<Game> games;
    std::set<std::string> seen;
    for (const std::string root : {"", "/mnt/ext0", "/mnt/ext1"}) {
        std::vector<std::string> names;
        files::list(root + "/user/app", &names);
        for (const std::string &id : names) {
            // Deja fuera las apps homebrew, que no tienen parches.
            if (!patches::isTitleId(id) || seen.count(id) ||
                (id.compare(0, 4, "CUSA") != 0 && !files::exists(patches::xmlPath(id))))
                continue;
            sfo::Info info;
            if (!readInfo(root, id, &info))
                continue;
            seen.insert(id);
            Game g;
            g.id = id;
            g.title = info.title.empty() ? id : info.title;
            g.version = info.version;
            attachPatches(&g);
            games.push_back(g);
        }
    }
    std::sort(games.begin(), games.end(), [](const Game &a, const Game &b) {
        return rank(a) != rank(b) ? rank(a) < rank(b) : a.title < b.title;
    });
    return games;
}

std::string gameTitle(const std::string &root, const std::string &id) {
    sfo::Info info;
    return readInfo(root, id, &info) ? info.title : "";
}
