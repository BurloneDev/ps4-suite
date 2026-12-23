// Ajustes de la suite, guardados en /data/ps4suite/ajustes.ini.
#pragma once
#include <string>

namespace settings {

extern const char kFolder[], kFile[];

struct Data {
    bool remember = true; // aplicar el ultimo umbral al abrir
    int target = 0;       // ultimo umbral aplicado; 0 = ninguno todavia
    int alert = 85;       // aviso de temperatura; 0 = apagado

    bool operator==(const Data &o) const {
        return remember == o.remember && target == o.target && alert == o.alert;
    }
};

constexpr int kAlertMin = 70, kAlertMax = 95, kAlertStep = 5;
int nextAlert(int alert, int step); // recorre apagado, 70, 75 ... 95

Data parse(const std::string &text); // lo que falta o no es valido queda por defecto
std::string format(const Data &d);
Data load();
bool save(const Data &d); // no escribe si el archivo ya dice lo mismo

} // namespace settings
