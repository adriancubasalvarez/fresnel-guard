/**
 * Pantalla de 320 × 240 compuesta por franjas, para placas sin PSRAM.
 *
 * La imagen entera ocupa 150 KB seguidos, que un ESP32 no tiene. Se dibuja
 * varias veces, cada una recortada a una franja, y todas las filas de la
 * pantalla apuntan a la misma memoria de 30 KB. Quien dibuja no se entera.
 */
#pragma once
#include <LovyanGFX.hpp>
#include <lgfx/v1/panel/Panel_FrameBufferBase.hpp>
#include <cstdlib>

class Franjas : public lgfx::LGFX_Device {
public:
    static const int ANCHO = 320, ALTO = 240, FILAS = 48;

    bool crear()
    {
        if (!panel_.reservar()) return false;
        setPanel(&panel_);
        return init();
    }

    /* dibuja(g) pinta la pantalla entera; enviar(y, pixeles) manda cada franja */
    template <class D, class E> void pintar(D dibuja, E enviar)
    {
        for (int y = 0; y < ALTO; y += FILAS) {
            setClipRect(0, y, ANCHO, FILAS);
            dibuja(*this);
            enviar(y, (const lgfx::swap565_t *)panel_.memoria);
        }
        clearClipRect();
    }

private:
    struct Panel : public lgfx::Panel_FrameBufferBase {
        uint8_t *memoria = nullptr, *filas[ALTO];
        bool reservar()
        {
            if (!memoria) memoria = (uint8_t *)malloc(ANCHO * FILAS * 2);
            if (!memoria) return false;
            for (int y = 0; y < ALTO; y++) filas[y] = memoria + (y % FILAS) * ANCHO * 2;
            _lines_buffer = filas;
            auto c = config();
            c.memory_width = c.panel_width = ANCHO;
            c.memory_height = c.panel_height = ALTO;
            config(c);
            setColorDepth(lgfx::rgb565_2Byte);
            return true;
        }
    };
    Panel panel_;
};
