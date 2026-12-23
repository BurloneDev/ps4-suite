// Limpiador por lista blanca: solo se borra lo que classify() reconoce.
#pragma once
#include <stdint.h>
#include <string>
#include <vector>

namespace cleaner {

enum Category { Dumps, BrowserCache, GoldhenLogs, kCategories, None = -1 };

// Volcados y logs mas nuevos que esto se conservan.
constexpr int64_t kMinAgeSeconds = 24 * 3600;

struct Item { std::string path; int64_t size; Category category; };
struct Group { uint64_t bytes = 0; int files = 0, recent = 0; };

struct Scan {
    std::vector<Item> items;
    Group groups[kCategories];
};

struct Outcome { uint64_t bytes = 0; int files = 0, failed = 0; };

// Unica regla que decide si una ruta se puede borrar. Se aplica al escanear y
// otra vez justo antes de borrar.
Category classify(const std::string &path);

Scan scan();                                                  // no modifica nada
Outcome clean(const Scan &s, const bool (&selected)[kCategories]);

} // namespace cleaner
