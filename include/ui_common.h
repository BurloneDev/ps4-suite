// Colores, medidas y piezas que comparten todas las pestañas.
#pragma once
#include <stdint.h>
#include <string>
#include "canvas.h"
#include "perf_state.h"

constexpr Color kBg = {11, 13, 19}, kPanel = {24, 28, 38}, kChip = {40, 46, 60},
                kTrack = {47, 54, 70}, kText = {238, 241, 246}, kDim = {158, 168, 186},
                kFaint = {118, 128, 146}, kGreen = {74, 208, 130}, kYellow = {244, 194, 72},
                kRed = {246, 104, 98}, kAccent = {92, 160, 255}, kSelected = {33, 54, 92},
                kPink = {232, 130, 190};

constexpr int kLeft = 80, kWidth = 1760, kTop = 236, kBottom = 868, kRadius = 18;
constexpr int kHintY = 968, kHintY2 = 1014;

void card(Canvas &c, int x, int y, int w, int h, Color color = kPanel);
// Panel con una franja de color a la izquierda.
void accentCard(Canvas &c, int x, int y, int w, int h, Color accent, Color color = kPanel);
// Fila de lista: fondo y marca de seleccion.
void row(Canvas &c, int x, int y, int w, int h, Color color, bool marked);
void textRight(Canvas &c, int right, int y, const std::string &s, const Font &f, Color fg, Color bg);
void textCenter(Canvas &c, int x, int w, int y, const std::string &s, const Font &f, Color fg, Color bg);
void bar(Canvas &c, int x, int y, int w, int h, uint64_t part, uint64_t total, Color color);
// Etiqueta de estado alineada a la derecha; devuelve su x izquierda.
int badge(Canvas &c, int right, int y, const std::string &s, Color fg);
void messageBar(Canvas &c, const std::string &text, Color color);

// Boton del mando: X O S T D dibujan el simbolo; otro texto, una tecla
// ("L2/R2" dibuja dos). Devuelve la x final.
int button(Canvas &c, int x, int y, const char *name);
int buttonWidth(const char *name);
// Botones y lo que hacen. Devuelven la x del siguiente.
int hint(Canvas &c, int x, int y, const char *name, const std::string &action);
int hintToggle(Canvas &c, int x, int y, const char *name, const char *what, const std::string &value,
               Color color);

void scrollBar(Canvas &c, int x, int y, int h, int first, int rows, int count);
// Primera fila visible para que la elegida quede a la vista.
int firstRow(int selected, int count, int rows);

Color temperatureColor(int celsius);
Color toneColor(perf::Tone t);
