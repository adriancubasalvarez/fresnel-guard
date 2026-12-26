/** Pantallas (320 × 240). Las comparten la placa y la prueba en PC. */
#pragma once
#include <LovyanGFX.hpp>
#include "../../include/enlace.h"
#include "../../include/luz.h"

enum Pantallas { PRINCIPAL, REGISTRO, AJUSTES, EMISOR_REMOTO };
enum Enlace { SIN_EMISOR, ANTIGUO, ENVIANDO, APLICADO };

struct Vista {
    static const int PUNTOS = 300;      // 30 s, uno cada 100 ms
    float caida[PUNTOS] = {0};
    uint8_t estado[PUNTOS] = {0};
    int pos = 0, paquetes = 0, rssi = 0;
    bool visto = false;
    int pantalla = PRINCIPAL, pagina = 0;
    bool confirmar = false;             // borrar pide un segundo toque
    /* Ajustes */
    bool ingles = false;
    bool sigilo = false;                // sin luces ni sonido; no cambia los demás ajustes
    int luz = LUZ_AVISOS;
    int volumen = 2, brillo = 2;        // volumen 0..3, brillo 0..2
    Config emisor = {1, 0, 2, 0};       // la que se le pide
    bool dormir = false;                // en pausa, el emisor duerme (algunas powerbanks se apagan)
    int enlace = SIN_EMISOR;
    void punto(const Barrera &b) { caida[pos] = b.caida(); estado[pos] = b.estado(); pos = (pos + 1) % PUNTOS; }
};

enum Boton { NINGUNO, CALIBRAR, PAUSA, VER_REGISTRO, VER_AJUSTES, VOLVER, MAS_REGISTRO, BORRAR,
             IDIOMA, VOLUMEN, MENOS, MAS, BRILLO, LUZ,
             VER_EMISOR, SIGILO, LED, AHORRO, POTENCIA, DORMIR };

void dibujar(lgfx::LGFXBase &g, const Vigilante &w, const Vista &v, uint32_t ahora);
Boton boton_en(int pantalla, int x, int y);
int paginas(const Vigilante &w);
