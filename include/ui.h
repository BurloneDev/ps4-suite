// Pantallas. Solo dibujan: no tocan archivos ni la consola.
#pragma once
#include "canvas.h"
#include "suite.h"

void drawScreen(Canvas &c, const suite::State &s);
void drawBusy(Canvas &c, const std::string &text, int percent = -1, const char *note = "");

// Contenido de cada modulo, bajo la barra de pestañas.
void drawThermal(Canvas &c, const thermal::State &s);
void drawFps(Canvas &c, const fps::State &s);
void drawPerf(Canvas &c, const perf::State &s); // Estado y Limpieza
void drawDisk(Canvas &c, const perf::State &s, const storage::State &space);
void drawPad(Canvas &c, const padtest::State &s);
void drawTools(Canvas &c, const tools::State &s);
