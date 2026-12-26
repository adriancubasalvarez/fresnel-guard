/**
 * Color del LED de la Freenove, con los efectos de Radio Mundial:
 *   - alguien cruza: tres destellos rojos y rojo fijo mientras siga ahí;
 *   - se va (con dos líneas): azul;  calibrando: azul respirando;
 *   - emisor perdido: ámbar respirando;
 *   - modo «siempre»: además, verde tenue si está libre y ámbar si hay
 *     movimiento cerca.
 * En pausa, apagado.
 */
#pragma once
#include "vigilante.h"

enum ModoLuz { LUZ_NO, LUZ_AVISOS, LUZ_SIEMPRE, NUM_LUZ };
struct Color { uint8_t r, g, b; };

/* De 0,1 a 1 y vuelta */
inline float respirar(uint32_t t, uint32_t periodo)
{
    return 0.1f + 0.9f * (0.5f - 0.5f * cosf(6.2831853f * (t % periodo) / periodo));
}

/* brillo: 0 bajo, 1 medio, 2 alto */
inline Color color_luz(const Vigilante &w, int modo, int brillo, uint32_t t)
{
    if (modo == LUZ_NO || w.pausada()) return {0, 0, 0};
    float r = 0, g = 0, b = 0, k = 0;
    const Vigilante::Evento *e = w.cuantos() ? &w.evento(0) : nullptr;
    uint32_t hace = e ? t - e->inicio : UINT32_MAX;
    switch (w.linea[0].estado()) {
    case Barrera::CORTADA:
        r = 1; k = hace < 1500 && hace % 500 >= 200 ? 0 : 1;
        break;
    case Barrera::SIN_SENAL: r = 1; g = 0.55f; k = respirar(t, 1500); break;
    case Barrera::CALIBRANDO: g = 0.31f; b = 1; k = respirar(t, 2000); break;
    default:
        if (e && hace < 1500 && (e->tipo == Vigilante::CRUCE || e->tipo == Vigilante::VIENE || e->tipo == Vigilante::CERCA)) {
            r = 1; k = hace % 500 < 200;    // cruce rápido: que se vean los tres
        } else if (e && hace < 3000 && e->tipo == Vigilante::SE_VA) {
            g = 0.31f; b = 1; k = 1;
        } else if (modo == LUZ_SIEMPRE) {
            k = 0.4f;
            if (w.linea[0].estado() == Barrera::CERCA) { r = 1; g = 0.55f; } else g = 1;
        }
    }
    /* El ojo ve la luz más o menos al cuadrado: así el brillo sube parejo */
    static const float BRILLOS[3] = {0.3f, 0.6f, 1.0f};
    k *= BRILLOS[brillo];
    auto sale = [k](float x) { return (uint8_t)(x * k * x * k * 255 + 0.5f); };
    return {sale(r), sale(g), sale(b)};
}
