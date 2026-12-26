/**
 * Junta una o dos barreras: lleva el registro, la pausa y la dirección.
 *
 * Línea 0: emisor 1, junto a la puerta. Línea 1: emisor 2, más lejos; se usa
 * sola en cuanto se oye. Lejos y luego cerca = viene; al revés = se va.
 *
 * No depende de Arduino, para poder probarlo en el ordenador.
 */
#pragma once
#include "barrera.h"

class Vigilante {
public:
    enum Tipo { CRUCE, CERCA, LEJOS, VIENE, SE_VA, PERDIDO };
    enum Aviso { NADA, SUAVE, FUERTE };
    struct Evento { uint32_t numero, inicio, dura; float db; Tipo tipo; };
    static const int MAXIMO = 60;
    static const uint32_t MS_PAREJA = 4000;

    Barrera linea[2];

    void calibrar(uint32_t t) { linea[0].calibrar(t); linea[1].calibrar(t); }
    void sensibilidad(int s) { linea[0].sensibilidad(s); linea[1].sensibilidad(s); }
    void pausar(bool p) { pausa_ = p; abierto_[0] = abierto_[1] = -1; }
    bool pausada() const { return pausa_; }
    bool dosLineas() const { return dos_; }

    void borrar(uint32_t t)
    {
        n_ = 0;
        total_ = 0;
        desde_ = t;
        abierto_[0] = abierto_[1] = -1;
    }
    int cuantos() const { return n_; }
    uint32_t total() const { return total_; }
    uint32_t desde() const { return desde_; }
    /* 0 = el más reciente */
    const Evento &evento(int i) const { return e_[(sig_ - 1 - i + 2 * MAXIMO) % MAXIMO]; }

    /* Llamar cada 100 ms */
    Aviso evaluar(uint32_t t)
    {
        bool corte[2];
        for (int k = 0; k < 2; k++) corte[k] = linea[k].evaluar(t);
        if (linea[1].estado() >= Barrera::LIBRE) { dos_ = true; oida2_ = t; }
        else if (linea[1].estado() == Barrera::SIN_SENAL && t - oida2_ > 5000) dos_ = false;

        Aviso a = NADA;
        /* El emisor de la puerta se calla 2 s: sin él no hay vigilancia */
        if (linea[0].estado() == Barrera::SIN_SENAL) {
            if (viva_ && ++muda_ == 20) {
                viva_ = false;
                if (!pausa_) { anotar(PERDIDO, t); a = SUAVE; }
            }
        } else { viva_ = true; muda_ = 0; }
        if (pausa_) return NADA;

        /* Primero la lejana: si se cortan a la vez, se toma como que viene */
        if (corte[1]) {
            if (suelto(CERCA, t)) { ultimo().tipo = SE_VA; }
            else { abierto_[1] = anotar(LEJOS, t); }
        }
        if (corte[0]) {
            if (dos_ && suelto(LEJOS, t)) {
                ultimo().tipo = VIENE;
                abierto_[0] = (sig_ - 1 + MAXIMO) % MAXIMO;
                a = FUERTE;
            } else {
                abierto_[0] = anotar(dos_ ? CERCA : CRUCE, t);
                a = dos_ ? SUAVE : FUERTE;
            }
        }
        for (int k = 0; k < 2; k++) {
            if (abierto_[k] < 0) continue;
            Evento &e = e_[abierto_[k]];
            if (linea[k].estado() == Barrera::CORTADA) {
                e.db = std::max(e.db, linea[k].caida());
                e.dura = t - e.inicio;
            } else abierto_[k] = -1;
        }
        return a;
    }

private:
    Evento e_[MAXIMO] = {};
    int sig_ = 0, n_ = 0, muda_ = 0, abierto_[2] = {-1, -1};
    uint32_t total_ = 0, desde_ = 0, oida2_ = 0;
    bool pausa_ = false, dos_ = false, viva_ = false;

    Evento &ultimo() { return e_[(sig_ - 1 + MAXIMO) % MAXIMO]; }
    bool suelto(Tipo tipo, uint32_t t) { return n_ && ultimo().tipo == tipo && t - ultimo().inicio <= MS_PAREJA; }
    int anotar(Tipo tipo, uint32_t t)
    {
        int i = sig_;
        if (tipo != PERDIDO) total_++;
        e_[i] = {total_, t, 0, 0, tipo};
        sig_ = (sig_ + 1) % MAXIMO;
        if (n_ < MAXIMO) n_++;
        for (int k = 0; k < 2; k++) if (abierto_[k] == i) abierto_[k] = -1;
        return i;
    }
};
