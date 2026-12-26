/**
 * Detector de movimiento a partir de la señal WiFi (CSI).
 *
 * El CSI dice con qué fuerza llega cada una de las ~50 frecuencias en que se
 * reparte la señal. Si nada se mueve, ese dibujo se mantiene; si alguien se
 * mueve, los rebotes cambian y el dibujo tiembla. Medimos ese temblor.
 * Si la persona está cerca de la línea router-placa, todas las frecuencias
 * suben y bajan a la vez y el dibujo no cambia: para eso se mira también la
 * potencia recibida (RSSI). Cuenta la que más se salga de lo normal.
 *
 * No depende de Arduino, para poder probarlo en el ordenador.
 */
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

class Detector {
public:
    enum Fase { ESPERA, MIDIENDO, LISTO };
    enum Estado { SIN_DATOS, SIN_MOVIMIENTO, MOVIMIENTO, MUCHO_MOVIMIENTO };

    static const int BYTES_CSI = 128;           // 64 frecuencias × (imag, real)
    static const uint32_t MS_ESPERA = 5000;     // para dejarlo quieto y apartarse
    static const uint32_t MS_MEDIR = 10000;

    void calibrar(uint32_t ahora)
    {
        fase_ = ESPERA;
        inicio_ = ahora;
        intentos_ = 0;
        reiniciarEstado();
    }

    /* Un paquete recibido del router */
    void agregar(const int8_t *csi, int rssi, uint32_t ahora)
    {
        float a[NF];
        float suma = 0;
        for (int i = 0; i < NF; i++) {
            /* Útiles: 2..26 y 38..63. El resto son guardas, la central, y la
             * 1, que en el ESP32 puede venir con basura. */
            int k = i < 25 ? i + 2 : i + 13;
            float im = csi[2 * k], re = csi[2 * k + 1];
            a[i] = std::sqrt(im * im + re * re);
            suma += a[i];
        }
        float media = suma / NF;
        if (media < 1.0f) return;
        /* Dividir por la media quita los saltos de ganancia del receptor */
        for (float &v : a) v /= media;

        if (nPrevios_ >= 2) {
            /* Mediana de tres paquetes: un paquete estropeado no cuenta */
            Muestra &m = anillo_[pos_];
            for (int i = 0; i < NF; i++) {
                float x = previo_[0][i], y = previo_[1][i], z = a[i];
                m.a[i] = std::max(std::min(x, y), std::min(std::max(x, y), z));
            }
            m.t = ahora;
            m.rssi = rssi;
            pos_ = (pos_ + 1) % NV;
            if (n_ < NV) n_++;
        }
        std::copy(previo_[1], previo_[1] + NF, previo_[0]);
        std::copy(a, a + NF, previo_[1]);
        if (nPrevios_ < 2) nPrevios_++;
    }

    /* Llamar cada 100 ms */
    void evaluar(uint32_t ahora)
    {
        temblor_ = medir(ahora, potencia_);
        if (temblor_ < 0) {
            sinDatos_ = true;
            estado_ = SIN_DATOS;
            sobre_ = mucho_ = bajo_ = 0;
            if (fase_ != LISTO) {       // no calibrar sin señal
                fase_ = ESPERA;
                inicio_ = ahora;
            }
            return;
        }
        sinDatos_ = false;

        if (fase_ == ESPERA && ahora - inicio_ >= MS_ESPERA) {
            fase_ = MIDIENDO;
            inicio_ = ahora;
            medidas_.clear();
            medidasP_.clear();
        } else if (fase_ == MIDIENDO) {
            medidas_.push_back(temblor_);
            medidasP_.push_back(potencia_);
            if (ahora - inicio_ >= MS_MEDIR) terminarCalibracion(ahora);
        }
        if (fase_ == LISTO) decidir();
    }

    void sensibilidad(int s) { sens_ = std::max(1, std::min(5, s)); }
    int sensibilidad() const { return sens_; }
    Fase fase() const { return fase_; }
    Estado estado() const { return estado_; }
    bool sinDatos() const { return sinDatos_; }
    bool repitiendo() const { return intentos_ > 0; }
    bool dudosa() const { return dudosa_; }
    float temblor() const { return temblor_; }

    float umbral() const { return normal_ + (base_ - normal_) * factor(); }
    float potencia() const { return potencia_; }
    float umbralPotencia() const { return normalP_ + (baseP_ - normalP_) * factor(); }
    /* 1 = justo en el umbral */
    float nivel() const
    {
        if (fase_ != LISTO || temblor_ < 0) return 0;
        return std::max(temblor_ / umbral(), potencia_ / umbralPotencia());
    }

    float progreso(uint32_t ahora) const
    {
        float total = fase_ == ESPERA ? MS_ESPERA : MS_MEDIR;
        return std::min(1.0f, (ahora - inicio_) / total);
    }

private:
    float factor() const
    {
        static const float F[5] = {2.5f, 1.6f, 1.0f, 0.7f, 0.5f};
        return F[sens_ - 1];
    }
    static const int NF = 51;   // frecuencias usadas
    static const int NV = 60;   // paquetes guardados
    static const uint32_t VENTANA_MS = 1200;
    struct Muestra { uint32_t t; float rssi; float a[NF]; };

    Muestra anillo_[NV];
    float previo_[2][NF];
    int nPrevios_ = 0, pos_ = 0, n_ = 0;
    Fase fase_ = ESPERA;
    Estado estado_ = SIN_DATOS;
    bool sinDatos_ = true, dudosa_ = false;
    uint32_t inicio_ = 0;
    int intentos_ = 0, sens_ = 3, sobre_ = 0, mucho_ = 0, bajo_ = 0;
    float temblor_ = -1, normal_ = 0.02f, base_ = 0.04f;
    float potencia_ = 0, normalP_ = 0.3f, baseP_ = 1;
    std::vector<float> medidas_, medidasP_;

    void reiniciarEstado()
    {
        estado_ = SIN_MOVIMIENTO;
        sobre_ = mucho_ = bajo_ = 0;
    }

    /* Media sin el 15 % más alto: unos pocos paquetes estropeados no cuentan,
     * y un movimiento de verdad afecta a casi todos */
    static float mediaRecortada(float *v, int n)
    {
        std::sort(v, v + n);
        int m = n - n * 15 / 100;
        float s = 0;
        for (int i = 0; i < m; i++) s += v[i];
        return s / m;
    }

    /* Variación en el último segundo: del dibujo (devuelve -1 si faltan
     * paquetes) y de la potencia, en dB */
    float medir(uint32_t ahora, float &potencia) const
    {
        int usados[NV], n = 0;
        for (int i = 0; i < n_; i++)
            if (ahora - anillo_[i].t <= VENTANA_MS) usados[n++] = i;
        if (n < 15) return -1;
        float media[NF] = {0}, mediaR = 0, e[NV], eR[NV];
        for (int j = 0; j < n; j++) {
            for (int f = 0; f < NF; f++) media[f] += anillo_[usados[j]].a[f] / n;
            mediaR += anillo_[usados[j]].rssi / n;
        }
        for (int j = 0; j < n; j++) {
            e[j] = 0;
            for (int f = 0; f < NF; f++) e[j] += std::fabs(anillo_[usados[j]].a[f] - media[f]) / NF;
            eR[j] = std::fabs(anillo_[usados[j]].rssi - mediaR);
        }
        potencia = mediaRecortada(eR, n);
        return mediaRecortada(e, n);
    }

    void terminarCalibracion(uint32_t ahora)
    {
        std::vector<float> v = medidas_;
        std::sort(v.begin(), v.end());
        float med = v[v.size() / 2], p95 = v[v.size() * 95 / 100];
        for (float &x : v) x = std::fabs(x - med);
        std::sort(v.begin(), v.end());
        float desvio = 1.4826f * v[v.size() / 2];

        /* Si algo se movió mientras medía, repetir (dos veces como mucho) */
        dudosa_ = p95 > 1.8f * med;
        if (dudosa_ && intentos_ < 2) {
            intentos_++;
            fase_ = ESPERA;
            inicio_ = ahora;
            return;
        }
        normal_ = med;
        base_ = std::max(std::max(med * 1.6f, p95 * 1.35f), med + 8 * desvio);
        std::vector<float> q = medidasP_;
        std::sort(q.begin(), q.end());
        normalP_ = q[q.size() / 2];
        /* La potencia llega en dB enteros: por debajo de 0,8 no es fiable */
        baseP_ = std::max(0.8f, std::max(normalP_ * 1.8f, q[q.size() * 95 / 100] * 1.5f));
        fase_ = LISTO;
        intentos_ = 0;
        reiniciarEstado();
    }

    /* Pide 3 medidas seguidas para avisar y 1 s de calma para soltar */
    void decidir()
    {
        float n = nivel();
        sobre_ = n > 1.0f ? sobre_ + 1 : 0;
        mucho_ = n > 2.5f ? mucho_ + 1 : 0;
        bajo_ = n < 0.9f ? bajo_ + 1 : 0;
        if (estado_ == SIN_DATOS) estado_ = SIN_MOVIMIENTO;
        if (mucho_ >= 3) estado_ = MUCHO_MOVIMIENTO;
        else if (sobre_ >= 3 && n < 2.0f) estado_ = MOVIMIENTO;
        else if (sobre_ >= 3 && estado_ == SIN_MOVIMIENTO) estado_ = MOVIMIENTO;
        else if (bajo_ >= 10) estado_ = SIN_MOVIMIENTO;
    }
};
