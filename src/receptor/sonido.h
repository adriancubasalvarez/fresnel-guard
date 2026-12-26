/** Pitidos por el altavoz de la Freenove. */
#pragma once
bool sonido_iniciar();      // después de Wire.begin()
void sonido_volumen(int v); // 0 (mudo) a 3
void sonido_avisar(bool fuerte);    // no espera a que termine
