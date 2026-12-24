#include "patch_bundle.h"

#include <string.h>

extern "C" const char bundleStart[], bundleEnd[], gamePatchEnd[], fliprateEnd[];
__asm__(".section .rodata\n"
        ".globl bundleStart\n"
        ".globl bundleEnd\n"
        "bundleStart: .incbin \"assets/patches.bin\"\n"
        "bundleEnd: .byte 0\n"
        "gamePatchStart: .incbin \"assets/game_patch.prx\"\n"
        ".globl gamePatchEnd\n"
        "gamePatchEnd: .incbin \"assets/fliprate_remover.prx\"\n"
        ".globl fliprateEnd\n"
        "fliprateEnd: .byte 0\n"
        ".text\n");

namespace bundle {

// Sin base, patches.bin esta vacio y lo primero es el byte nulo de bundleEnd.
bool hasPatches() { return *bundleStart != 0; }

bool find(const std::string &titleId, std::string *xml) {
    for (const char *doc = bundleStart; doc < bundleEnd; doc += strlen(doc) + 1) {
        const char *listEnd = strstr(doc, "</TitleID>");
        const char *id = strstr(doc, titleId.c_str());
        if (id && listEnd && id < listEnd) {
            *xml = doc;
            return true;
        }
    }
    return false;
}

bool plugin(const std::string &name, std::string *data) {
    if (name == "game_patch.prx")
        data->assign(bundleEnd + 1, gamePatchEnd);
    else if (name == "fliprate_remover.prx")
        data->assign(gamePatchEnd, fliprateEnd);
    else
        return false;
    return true;
}

} // namespace bundle
