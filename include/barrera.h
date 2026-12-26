/**
 * Decide si alguien corta la línea entre las dos antenas.
 *
 * - Cortar la línea: el cuerpo tapa la señal y la potencia (RSSI) cae.
 * - Moverse cerca: la señal tiembla (Detector) sin caer tanto.
 *
 * No depende de Arduino, para poder probarlo en el ordenador.
 */
#pragma once
#include "detector.h"

class Barrera {
public:
    enum Estado { CALIBRANDO, SIN_SENAL, LIBRE, CERCA, CORTADA };

    void calibrar(uint32_t ahora) { det_.calibrar(ahora); normales_.clear(); listo_ = false; estado_ = CALIBRANDO; sobre_ = bajo_ = mejor_ = lejos_ = seguidas_ = 0; }

    void agregar(const int8_t *csi, int rssi, uint32_t ahora)
    {
        det_.agregar(csi, rssi, ahora);
        r_[pos_] = rssi; t_[pos_] = ahora;
        pos_ = (pos_ + 1) % N;
        if (n_ < N) n_++;
    }

    /* Llamar cada 100 ms. Devuelve true en el momento en que se corta */
    bool evaluar(uint32_t ahora)
    {
        Detector::Fase antes = det_.fase();
        det_.evaluar(ahora);
        bool hay = mediana(ahora, potencia_);
        if (det_.sinDatos() || !hay) { estado_ = SIN_SENAL; sobre_ = bajo_ = 0; return false; }

        if (det_.fase() != Detector::LISTO) {
            if (det_.fase() == Detector::MIDIENDO) normales_.push_back(potencia_);
            else normales_.clear();
            estado_ = CALIBRANDO;
            return false;
        }
        if (antes != Detector::LISTO || !listo_) terminar();

        caida_ = normal_ - potencia_;
        /* Mucha más señal que al calibrar durante 3 s: han acercado una placa
         * y la referencia ya no vale */
        mejor_ = caida_ < -umbral() ? mejor_ + 1 : 0;
        if (mejor_ >= 30) { calibrar(ahora); return false; }
        /* Más de 20 dB menos durante 20 s y todo quieto: una persona no tapa
         * tanto sin moverse nada; han alejado una placa */
        lejos_ = caida_ > 20 && det_.nivel() < 1 ? lejos_ + 1 : 0;
        if (lejos_ >= 200) { calibrar(ahora); return false; }
        sobre_ = caida_ > umbral() ? sobre_ + 1 : 0;
        bajo_ = caida_ < 0.6f * umbral() ? bajo_ + 1 : 0;
        bool nuevo = false;
        if (estado_ != CORTADA && sobre_ >= 2) { estado_ = CORTADA; cruces_++; nuevo = true; }
        else if (estado_ != CORTADA || bajo_ >= 4)
            estado_ = det_.estado() >= Detector::MOVIMIENTO ? CERCA : LIBRE;
        /* La señal deriva unos dB con las horas: con la línea libre y sin
         * movimiento, la referencia la sigue despacio (~50 s) */
        if (estado_ == LIBRE) normal_ += 0.002f * (potencia_ - normal_);
        seguidas_ = estado_ == CORTADA ? seguidas_ + 1 : 0;
        return nuevo;
    }

    Estado estado() const { return estado_; }
    float caida() const { return listo_ && estado_ != SIN_SENAL ? caida_ : 0; }
    float umbral() const
    {
        static const float F[5] = {2.0f, 1.4f, 1.0f, 0.75f, 0.5f};
        return base_ * F[det_.sensibilidad() - 1];
    }
    /* Cortada más de 15 s: o hay alguien parado, o han alejado una placa */
    bool cortadaMucho() const { return seguidas_ > 150; }
    int cruces() const { return cruces_; }
    void sensibilidad(int s) { det_.sensibilidad(s); }
    int sensibilidad() const { return det_.sensibilidad(); }
    const Detector &detector() const { return det_; }

private:
    static const int N = 40;
    static const uint32_t VENTANA_MS = 250;
    Detector det_;
    int r_[N] = {0};
    uint32_t t_[N] = {0};
    int pos_ = 0, n_ = 0, sobre_ = 0, bajo_ = 0, cruces_ = 0, mejor_ = 0, lejos_ = 0, seguidas_ = 0;
    bool listo_ = false;
    Estado estado_ = CALIBRANDO;
    float potencia_ = 0, normal_ = 0, caida_ = 0, base_ = 4;
    std::vector<float> normales_;

    /* Media de los valores centrales: precisa y sin hacer caso a los raros */
    bool mediana(uint32_t ahora, float &sale) const
    {
        int v[N], n = 0;
        for (int i = 0; i < n_; i++) if (ahora - t_[i] <= VENTANA_MS) v[n++] = r_[i];
        if (n < 4) return false;
        std::sort(v, v + n);
        float s = 0;
        int c = 0;
        for (int i = n / 4; i < n - n / 4; i++) { s += v[i]; c++; }
        sale = s / c;
        return true;
    }

    void terminar()
    {
        if (normales_.empty()) normales_.push_back(potencia_);
        std::sort(normales_.begin(), normales_.end());
        size_t n = normales_.size();
        normal_ = normales_[n / 2];
        base_ = std::max(4.0f, 3 * (normal_ - normales_[n * 5 / 100]));   // dB
        listo_ = true;
        estado_ = LIBRE;
        sobre_ = bajo_ = 0;
    }
};
