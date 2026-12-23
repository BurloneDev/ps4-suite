#include "settings.h"

#include <stdlib.h>
#include <algorithm>
#include "fan_control.h"
#include "files.h"

namespace settings {

const char kFolder[] = "/data/ps4suite", kFile[] = "/data/ps4suite/ajustes.ini";

int nextAlert(int alert, int step) {
    constexpr int kCount = (kAlertMax - kAlertMin) / kAlertStep + 2;
    const int i = alert ? (alert - kAlertMin) / kAlertStep + 1 : 0;
    const int n = (i + step + kCount) % kCount;
    return n ? kAlertMin + (n - 1) * kAlertStep : 0;
}

Data parse(const std::string &text) {
    Data d;
    for (size_t start = 0; start < text.size();) {
        const size_t end = std::min(text.find('\n', start), text.size());
        const std::string line = text.substr(start, end - start);
        start = end + 1;
        const size_t eq = line.find('=');
        if (eq == std::string::npos)
            continue;
        const std::string key = line.substr(0, eq);
        const int value = atoi(line.c_str() + eq + 1);
        if (key == "recordar")
            d.remember = value != 0;
        else if (key == "umbral" && value >= fan::kMinTarget && value <= fan::kMaxTarget)
            d.target = value;
        else if (key == "alerta" && (value == 0 || (value >= kAlertMin && value <= kAlertMax &&
                                                    value % kAlertStep == 0)))
            d.alert = value;
    }
    return d;
}

std::string format(const Data &d) {
    return "recordar=" + std::to_string(d.remember) + "\numbral=" + std::to_string(d.target) +
           "\nalerta=" + std::to_string(d.alert) + "\n";
}

Data load() {
    std::string text;
    files::read(kFile, &text);
    return parse(text);
}

bool save(const Data &d) {
    std::string current;
    const std::string text = format(d);
    if (files::read(kFile, &current) && current == text)
        return true;
    return files::makeDir(kFolder) && files::writeAtomic(kFile, text);
}

} // namespace settings
