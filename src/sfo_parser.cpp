#include "sfo_parser.h"

#include <string.h>
#include "files.h"

namespace sfo {
namespace {

uint32_t le32(const uint8_t *p) {
    return p[0] | (p[1] << 8) | (p[2] << 16) | (uint32_t(p[3]) << 24);
}
uint32_t be32(const uint8_t *p) {
    return (uint32_t(p[0]) << 24) | (p[1] << 16) | (p[2] << 8) | p[3];
}

constexpr uint32_t kPkgMagic = 0x7F434E54;  // "\x7FCNT"
constexpr uint32_t kParamSfoId = 0x1000;
constexpr uint32_t kMaxEntries = 4096, kMaxSfoSize = 1 << 20;

} // namespace

bool parse(const std::string &data, Info *out) {
    const auto *d = reinterpret_cast<const uint8_t *>(data.data());
    const size_t size = data.size();
    if (size < 20 || memcmp(d, "\0PSF", 4) != 0)
        return false;
    const uint64_t keys = le32(d + 8), values = le32(d + 12), count = le32(d + 16);
    if (keys > size || values > size || count > (size - 20) / 16)
        return false;
    Info info;
    for (uint64_t i = 0; i < count; i++) {
        const uint8_t *e = d + 20 + i * 16;
        const uint64_t key = keys + (e[0] | (e[1] << 8));
        const uint64_t length = le32(e + 4), value = values + le32(e + 12);
        if (key >= size || value > size || length > size - value ||
            !memchr(d + key, 0, size - key))
            return false;
        const char *name = data.data() + key;
        std::string *field = !strcmp(name, "TITLE_ID") ? &info.titleId
                           : !strcmp(name, "TITLE")    ? &info.title
                           : !strcmp(name, "APP_VER")  ? &info.version : nullptr;
        if (field)
            field->assign(data.data() + value, strnlen(data.data() + value, length));
    }
    if (info.titleId.empty() || info.version.empty())
        return false;
    *out = info;
    return true;
}

bool readFromFile(const std::string &path, Info *out) {
    std::string data;
    return files::read(path, &data) && parse(data, out);
}

bool readFromPkg(const std::string &path, Info *out) {
    uint8_t header[0x20];
    if (!files::readAt(path, 0, header, sizeof header) || be32(header) != kPkgMagic)
        return false;
    const uint32_t count = be32(header + 0x10), table = be32(header + 0x18);
    if (count == 0 || count > kMaxEntries)
        return false;
    std::string entries(count * 32, '\0');
    if (!files::readAt(path, table, &entries[0], entries.size()))
        return false;
    for (uint32_t i = 0; i < count; i++) {
        const auto *e = reinterpret_cast<const uint8_t *>(entries.data()) + i * 32;
        if (be32(e) != kParamSfoId)
            continue;
        const uint32_t offset = be32(e + 16), size = be32(e + 20);
        if (size > kMaxSfoSize)
            return false;
        std::string data(size, '\0');
        return files::readAt(path, offset, &data[0], size) && parse(data, out);
    }
    return false;
}

} // namespace sfo
