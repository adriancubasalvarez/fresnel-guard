/** Lo que cambia de una placa a otra: pantalla, táctil y LED de color.
 *  freenove.cpp es la FNK0104 (ESP32-S3); cyd/placa.cpp, la CYD (ESP32). */
#pragma once
#include "dibujo.h"

bool placa_pantalla();              // la deja con el brillo a cero; false si falta memoria
void placa_iniciar();               // táctil y LED
void placa_brillo(uint8_t nivel);   // 0..255
void placa_error(const char *que);
void placa_pintar(const Vigilante &w, const Vista &v, uint32_t ahora);
bool placa_tocar(int &x, int &y);   // en la pantalla de 320 × 240
void placa_luz(Color c);
