#include "sys_monitor.h"

#include <stdio.h>

#include "os.h"

namespace monitor {
namespace {

constexpr uint64_t kPageSize = 16 * 1024; // la de la PS4, si no se puede preguntar

bool systemMemory(Snapshot &s) {
    int e1 = 0, e2 = 0, ignored = 0;
    uint64_t page = 0, free = 0, inactive = 0, cache = 0;
    const bool total = os::sysctlNumber("hw.physmem", &s.memTotal, &e1);
    bool pages = os::sysctlNumber("vm.stats.vm.v_free_count", &free, &e2);
    if (pages) {
        os::sysctlNumber("vm.stats.vm.v_inactive_count", &inactive, &ignored);
        os::sysctlNumber("vm.stats.vm.v_cache_count", &cache, &ignored);
    } else {
        pages = os::freePages(&free);
    }
    if (!os::sysctlNumber("hw.pagesize", &page, &ignored) || page < 4096)
        page = kPageSize;
    s.memFree = (free + inactive + cache) * page;
    s.memoryError = "Código " + std::to_string(e1) + " / " + std::to_string(e2);
    return total && pages && s.memTotal > 0 && s.memFree > 0 && s.memFree <= s.memTotal;
}

void readMemory(Snapshot &s) {
    s.memoryOk = systemMemory(s);
    if (!s.memoryOk && os::appMemory(&s.memTotal, &s.memFree) && s.memTotal > 0 &&
        s.memFree <= s.memTotal)
        s.memoryOk = s.memoryIsAppPool = true;
}

} // namespace

int Snapshot::diskFreePercent() const {
    return diskTotal ? static_cast<int>(diskFree * 100 / diskTotal) : 0;
}

Snapshot read() {
    Snapshot s;
    os::Space space;
    if (os::userSpace(&space, &s.diskError) && space.total > 0) {
        s.diskOk = true;
        s.diskTotal = space.total;
        s.diskUsed = space.used;
        s.diskFree = space.available;
    }
    readMemory(s);
    s.uptimeSeconds = os::uptimeUs() / 1000000;
    return s;
}

std::string formatDecimal(double value, int decimals) {
    char buf[48];
    snprintf(buf, sizeof buf, "%.*f", decimals, value);
    for (char *p = buf; *p; p++)
        if (*p == '.')
            *p = ',';
    return buf;
}

std::string formatBytes(uint64_t bytes) {
    if (bytes == 0)
        return "0 MB";
    const double mb = static_cast<double>(bytes) / (1024 * 1024);
    if (mb < 0.1)
        return "< 0,1 MB";
    if (mb < 1000)
        return formatDecimal(mb, 1) + " MB";
    return formatDecimal(mb / 1024, 1) + " GB";
}

std::string formatUptime(uint64_t s) {
    char buf[64];
    const unsigned long long days = s / 86400;
    const unsigned h = s / 3600 % 24, m = s / 60 % 60, sec = s % 60;
    if (days)
        snprintf(buf, sizeof buf, "%llu d %02u:%02u:%02u", days, h, m, sec);
    else
        snprintf(buf, sizeof buf, "%02u:%02u:%02u", h, m, sec);
    return buf;
}

} // namespace monitor
