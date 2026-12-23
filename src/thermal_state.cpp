#include "thermal_state.h"

#include <stdio.h>
#include <string.h>

namespace thermal {
namespace {

int clampTarget(int t) {
    return t < fan::kMinTarget ? fan::kMinTarget : t > fan::kMaxTarget ? fan::kMaxTarget : t;
}

void reportFailure(State &s, const fan::Controller &fc, fan::Result r) {
    s.messageKind = MessageKind::Bad;
    snprintf(s.message, sizeof s.message, "%s (0x%X)", fan::describe(r), unsigned(fc.lastError()));
}

void describeSelection(State &s) {
    s.messageKind = MessageKind::Info;
    if (s.selected == s.applied)
        snprintf(s.message, sizeof s.message, "%d °C ya está aplicado", s.selected);
    else
        snprintf(s.message, sizeof s.message, "Pulsa X para aplicar %d °C", s.selected);
}

// Perfil siguiente por temperatura, dando la vuelta al llegar al extremo.
int stepProfile(int target, bool next) {
    if (next) {
        for (const Profile &p : kProfiles)
            if (p.target > target)
                return p.target;
        return kProfiles[0].target;
    }
    for (int i = kProfileCount - 1; i >= 0; i--)
        if (kProfiles[i].target < target)
            return kProfiles[i].target;
    return kProfiles[kProfileCount - 1].target;
}

} // namespace

bool History::add(uint64_t seconds, int celsius) {
    const int64_t now = static_cast<int64_t>(seconds / kStepSeconds);
    if (now <= slot)
        return false;
    // Lo que no se midio, por ejemplo durante la prueba de disco, queda vacio.
    const int64_t steps = slot < 0 || now - slot > kSize ? kSize : now - slot;
    memmove(values, values + steps, static_cast<size_t>(kSize - steps));
    memset(values + kSize - steps, 0, static_cast<size_t>(steps));
    values[kSize - 1] = static_cast<uint8_t>(celsius > 0 && celsius < 256 ? celsius : 0);
    slot = now;
    return true;
}

bool History::range(int *low, int *high) const {
    *low = 255;
    *high = 0;
    for (const int v : values)
        if (v) {
            *low = v < *low ? v : *low;
            *high = v > *high ? v : *high;
        }
    return *high > 0;
}

bool applyTarget(State &s, fan::Controller &fc, int target, const char *format) {
    const fan::Result r = fc.setTarget(target);
    if (r == fan::Result::Ok) {
        s.selected = target;
        s.messageKind = MessageKind::Good;
        snprintf(s.message, sizeof s.message, format, target);
    } else {
        reportFailure(s, fc, r);
    }
    refresh(s, fc);
    return r == fan::Result::Ok;
}

int profileFor(int target) {
    for (int i = 0; i < kProfileCount; i++)
        if (kProfiles[i].target == target)
            return i;
    return -1;
}

void start(State &s, fan::Controller &fc) {
    s.device = fc.open();
    if (s.device != fan::Result::Ok) {
        refresh(s, fc);
        reportFailure(s, fc, s.device);
        return;
    }
    refresh(s, fc);
    s.selected = clampTarget(s.applied);
    s.messageKind = MessageKind::Info;
    snprintf(s.message, sizeof s.message, "Listo. Umbral actual: %d °C", s.applied);
}

bool refresh(State &s, fan::Controller &fc) {
    const int temperature = s.temperature, applied = s.applied;
    int t = 0;
    s.temperature = fc.readTemperature(&t) ? t : -1;
    fan::Table table;
    s.applied = fc.readTable(&table) == fan::Result::Ok ? table.target() : -1;
    return s.temperature != temperature || s.applied != applied;
}

void handle(State &s, fan::Controller &fc, uint32_t actions) {
    const int before = s.selected;
    if (actions & input::Up)
        s.selected = clampTarget(s.selected + 1);
    if (actions & input::Down)
        s.selected = clampTarget(s.selected - 1);
    if (actions & (input::Right | input::R2))
        s.selected = stepProfile(s.selected, true);
    if (actions & (input::Left | input::L2))
        s.selected = stepProfile(s.selected, false);
    if (s.selected != before && s.device == fan::Result::Ok)
        describeSelection(s);

    if (actions & input::Triangle) {
        s.selected = kFactoryTarget;
        applyTarget(s, fc, kFactoryTarget, "Valor de fábrica restaurado: %d °C");
    } else if (actions & input::Cross) {
        applyTarget(s, fc, s.selected, "Umbral de %d °C aplicado");
    }
}

} // namespace thermal
