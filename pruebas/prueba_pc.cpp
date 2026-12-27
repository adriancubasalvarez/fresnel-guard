/**
 * Pruebas en el ordenador con una señal WiFi SIMULADA: comprueban la lógica,
 * no lo que pasará con tu puerta y tu pasillo.
 */
#include <complex>
#include <cstdio>
#include <filesystem>
#include <random>
#include "../src/receptor/dibujo.h"
#include "../src/receptor/franjas.h"

using C = std::complex<double>;
static std::mt19937 azar;
static double normal(double s) { return std::normal_distribution<double>(0, s)(azar); }
static double uniforme() { return std::uniform_real_distribution<double>(0, 1)(azar); }

struct Mundo {
    double fuerza = 0.25;       // eco de la persona respecto a la señal directa
    double ruido = 0.03;
    double tapa = 0;             // dB que tapa quien corta la línea
    double recorrido = 5;       // metros
    double ecos[6][3];
    Mundo() { for (auto &e : ecos) { e[0] = 0.05 + 0.3 * uniforme(); e[1] = 6 + 20 * uniforme(); e[2] = 6.28 * uniforme(); } }
    int paquete(int8_t *b, bool roto)
    {
        double g = 30 * (uniforme() < 0.1 ? 1.4 : 1.0);   // saltos de ganancia
        double pot = 0;
        for (int k = 0; k < 64; k++) {
            int s = k < 32 ? k : k - 64;
            double f = 2.437e9 + s * 312500.0;
            auto eco = [&](double a, double m, double fase) { return std::polar(a, -6.283185307 * f * m / 3e8 + fase); };
            C h = eco(std::pow(10, -tapa / 20), 5, 0);
            for (auto &e : ecos) h += eco(e[0], e[1], e[2]);
            h += eco(fuerza, recorrido, 0);
            h += C(normal(ruido), normal(ruido));
            if (roto) h = C(normal(1), normal(1));
            pot += std::norm(h) / 64;
            h *= g;
            b[2 * k] = (int8_t)std::max(-127.0, std::min(127.0, std::round(h.imag())));
            b[2 * k + 1] = (int8_t)std::max(-127.0, std::min(127.0, std::round(h.real())));
        }
        return (int)std::lround(-50 + 10 * std::log10(pot) + normal(0.5));
    }
};

static Vista vista;
static void correr(Barrera &b, Mundo &m, uint32_t &t, double seg, double vel = 0)
{
    for (uint32_t fin = t + (uint32_t)(seg * 1000); t < fin; t += 10) {
        m.recorrido += vel * 0.01;
        if (uniforme() > 0.05) {
            int8_t c[128];
            int r = m.paquete(c, uniforme() < 0.01);
            b.agregar(c, r, t);
        }
        if (t % 100 == 0) { b.evaluar(t); vista.punto(b); }
    }
}

static void guardar(LGFX_Sprite &s, const char *nombre)
{
    FILE *f = fopen((std::string("pruebas/salida/") + nombre + ".ppm").c_str(), "wb");
    fprintf(f, "P6 320 240 255\n");
    for (int y = 0; y < 240; y++)
        for (int x = 0; x < 320; x++) {
            auto c = s.readPixelRGB(x, y);
            uint8_t p[3] = {c.r, c.g, c.b};
            fwrite(p, 1, 3, f);
        }
    fclose(f);
}

static int fallos = 0;
static void comprobar(bool ok, const char *que) { printf("%s %s\n", ok ? "BIEN " : "FALLO", que); fallos += !ok; }

/* La señal baja 6 dB en 10 minutos: no es un cruce, y después sigue detectando */
static void comprobarDeriva()
{
    azar.seed(11);
    static Barrera b;
    Mundo m;
    for (auto &e : m.ecos) e[0] *= 0.4;
    uint32_t t = 1000;
    b.calibrar(t);
    correr(b, m, t, 17);
    for (int i = 0; i < 600; i++) { m.tapa = i * 0.01; correr(b, m, t, 1); }
    comprobar(b.cruces() == 0, "una deriva lenta de 6 dB no cuenta como cruce");
    m.tapa += 12; correr(b, m, t, 1);
    comprobar(b.cruces() == 1, "y despues detecta un cruce");
}

struct Escena {
    Vigilante w;
    Mundo m[2];
    uint32_t t = 1000;
    bool enciende[2] = {true, false};
    int fuertes = 0, suaves = 0;
    void correr(double seg)
    {
        for (uint32_t fin = t + (uint32_t)(seg * 1000); t < fin; t += 10) {
            for (int k = 0; k < 2; k++) {
                if (!enciende[k] || uniforme() < 0.05) continue;
                int8_t c[128];
                int r = m[k].paquete(c, false);
                w.linea[k].agregar(c, r, t);
            }
            if (t % 100 == 0) {
                Vigilante::Aviso a = w.evaluar(t);
                fuertes += a == Vigilante::FUERTE;
                suaves += a == Vigilante::SUAVE;
                vista.punto(w.linea[0]);
            }
        }
    }
    void cortar(int k) { m[k].tapa = 14; correr(0.7); m[k].tapa = 0; correr(0.8); }
};

static void comprobarVigilante()
{
    azar.seed(21);
    static Escena e;
    Vigilante &w = e.w;
    for (auto &m : e.m) for (auto &x : m.ecos) x[0] *= 0.3;
    vista = Vista();
    vista.rssi = -58; vista.paquetes = 96; vista.visto = true;
    LGFX_Sprite s;
    s.setColorDepth(16);
    s.createSprite(320, 240);
    /* La CYD dibuja por franjas: tiene que salir lo mismo */
    static Franjas franjas;
    comprobar(franjas.crear(), "crea las franjas de la CYD");
    int distintos = 0, trozos = 0;
    auto foto = [&](int pantalla, bool ingles, const char *nombre) {
        vista.pantalla = pantalla; vista.ingles = ingles;
        dibujar(s, w, vista, e.t); guardar(s, nombre);
        franjas.pintar([&](lgfx::LGFXBase &g) { dibujar(g, w, vista, e.t); }, [&](int y, const lgfx::swap565_t *p) {
            trozos++;
            distintos += memcmp(p, (const uint8_t *)s.getBuffer() + y * 640, Franjas::FILAS * 640) != 0;
        });
    };
    w.calibrar(e.t); w.borrar(e.t);
    e.correr(3); foto(PRINCIPAL, false, "01");
    e.correr(14);
    e.cortar(0); e.correr(5);
    comprobar(w.total() == 1 && w.evento(0).tipo == Vigilante::CRUCE && e.fuertes == 1, "una linea: apunta el cruce y avisa");
    comprobar(w.evento(0).dura >= 400 && w.evento(0).dura <= 1200 && w.evento(0).db > 4, "apunta duracion y caida");
    w.pausar(true); e.cortar(0); foto(PRINCIPAL, true, "02");
    comprobar(w.total() == 1 && e.fuertes == 1, "en pausa ni avisa ni apunta");
    w.pausar(false); e.correr(5);

    e.enciende[1] = true; w.linea[1].calibrar(e.t); e.correr(18);
    comprobar(w.dosLineas(), "usa la segunda linea al oirla");
    e.fuertes = e.suaves = 0;
    e.cortar(1); e.m[0].tapa = 14; e.correr(0.7); foto(PRINCIPAL, false, "03"); foto(PRINCIPAL, true, "04"); e.m[0].tapa = 0; e.correr(6);
    comprobar(w.evento(0).tipo == Vigilante::VIENE && w.total() == 2 && e.fuertes == 1, "lejos y luego cerca: viene, aviso fuerte");
    e.cortar(0); e.cortar(1); e.correr(6);
    comprobar(w.evento(0).tipo == Vigilante::SE_VA && w.total() == 3 && e.fuertes == 1, "cerca y luego lejos: se va");
    e.cortar(1); e.correr(6);
    comprobar(w.evento(0).tipo == Vigilante::LEJOS && w.total() == 4 && e.fuertes == 1, "solo lejos: pasa de largo, sin aviso");
    e.enciende[0] = false; e.correr(4); foto(PRINCIPAL, false, "05");
    comprobar(w.evento(0).tipo == Vigilante::PERDIDO && w.total() == 4 && e.suaves == 2, "si se apaga el emisor avisa y lo apunta");
    e.enciende[0] = true; e.correr(4);
    for (int i = 0; i < 4; i++) { e.cortar(0); e.correr(5); }
    vista.sigilo = true;
    e.m[0].tapa = 14; e.correr(0.7); foto(PRINCIPAL, false, "14"); e.m[0].tapa = 0; e.correr(5);
    foto(AJUSTES, true, "15"); foto(EMISOR_REMOTO, false, "16");
    vista.sigilo = false; foto(PRINCIPAL, true, "17");
    vista.pagina = 0; foto(REGISTRO, false, "06"); foto(REGISTRO, true, "07");
    comprobar(paginas(w) >= 2, "el registro pasa de pagina");
    foto(AJUSTES, false, "08"); foto(AJUSTES, true, "09");
    vista.emisor = {0, 1, 1, 0}; vista.enlace = APLICADO; foto(EMISOR_REMOTO, false, "11");
    vista.enlace = ANTIGUO; vista.dormir = true; foto(EMISOR_REMOTO, true, "12"); vista.dormir = false;
    w.pausar(true); vista.enlace = APLICADO; foto(PRINCIPAL, false, "13"); w.pausar(false);
    for (int i = 0; i < 70; i++) e.cortar(0);
    comprobar(w.cuantos() == Vigilante::MAXIMO && w.evento(0).numero == w.total(), "guarda los ultimos 60");
    w.borrar(e.t); vista.confirmar = false; foto(REGISTRO, false, "10");
    comprobar(w.cuantos() == 0 && w.total() == 0, "borrar deja el registro a cero");
    printf("Franjas distintas: %d de %d\n", distintos, trozos);
    comprobar(trozos == 17 * 5 && distintos == 0, "por franjas sale la misma imagen");
    e.cortar(0);
    comprobar(w.total() == 1, "y vuelve a contar desde 1");
    comprobar(boton_en(PRINCIPAL, 40, 220) == CALIBRAR && boton_en(PRINCIPAL, 120, 220) == PAUSA && boton_en(PRINCIPAL, 200, 220) == VER_REGISTRO
              && boton_en(PRINCIPAL, 280, 220) == VER_AJUSTES && boton_en(PRINCIPAL, 200, 60) == NINGUNO && boton_en(PRINCIPAL, 40, 15) == SIGILO && boton_en(REGISTRO, 260, 220) == BORRAR
              && boton_en(REGISTRO, 50, 220) == VOLVER && boton_en(AJUSTES, 240, 47) == IDIOMA && boton_en(AJUSTES, 240, 81) == VOLUMEN
              && boton_en(AJUSTES, 190, 115) == MENOS && boton_en(AJUSTES, 290, 115) == MAS && boton_en(AJUSTES, 240, 149) == BRILLO
              && boton_en(AJUSTES, 240, 183) == LUZ && boton_en(AJUSTES, 260, 220) == VER_EMISOR && boton_en(EMISOR_REMOTO, 240, 47) == LED && boton_en(EMISOR_REMOTO, 240, 81) == AHORRO
              && boton_en(EMISOR_REMOTO, 240, 115) == POTENCIA && boton_en(EMISOR_REMOTO, 240, 149) == DORMIR && boton_en(EMISOR_REMOTO, 50, 220) == VOLVER, "botones de las tres pantallas");
}

/* Pausa con el emisor dormido, y modo ahorro (40 paquetes por segundo) */
static void comprobarAhorro()
{
    azar.seed(31);
    static Escena e;
    Vigilante &w = e.w;
    for (auto &x : e.m[0].ecos) x[0] *= 0.3;
    w.calibrar(e.t); w.borrar(e.t);
    e.correr(18);
    w.pausar(true); e.enciende[0] = false; e.correr(20);
    w.pausar(false); e.correr(1); e.enciende[0] = true; e.correr(5);
    comprobar(w.cuantos() == 0 && w.linea[0].estado() == Barrera::LIBRE, "tras la pausa vigila sin recalibrar ni aviso falso");
    e.cortar(0);
    comprobar(w.total() == 1, "y detecta el siguiente cruce");

    e.correr(5);
    e.m[0].tapa = 14; e.correr(40);
    comprobar(w.linea[0].estado() == Barrera::CORTADA, "alguien parado 40 s sigue en rojo");
    e.m[0].tapa = 0; e.correr(5);
    comprobar(w.linea[0].estado() == Barrera::LIBRE, "y al irse queda libre");
    /* Alejar la placa baja toda la señal, también los rebotes */
    static Barrera lejos;
    lejos = Barrera();
    uint32_t t = 1000;
    lejos.calibrar(t);
    int resta = 0;
    auto va = [&](double seg) {
        for (uint32_t fin = t + (uint32_t)(seg * 1000); t < fin; t += 10) {
            int8_t c[128];
            int r = e.m[0].paquete(c, false);
            lejos.agregar(c, r - resta, t);
            if (t % 100 == 0) lejos.evaluar(t);
        }
    };
    va(17); resta = 30; va(10);
    comprobar(lejos.estado() == Barrera::CORTADA, "al alejar una placa se pone en rojo");
    va(30);
    comprobar(lejos.estado() == Barrera::LIBRE, "y se calibra sola, sin quedarse atascada");
    auto luz = [&](int modo) { return color_luz(w, modo, 2, e.t); };
    e.correr(5);
    comprobar(luz(LUZ_AVISOS).g == 0 && luz(LUZ_SIEMPRE).g > 0 && luz(LUZ_SIEMPRE).r == 0, "luz: libre, verde solo en modo siempre");
    e.m[0].tapa = 14; e.correr(3);
    comprobar(luz(LUZ_AVISOS).r == 255 && luz(LUZ_AVISOS).g == 0 && luz(LUZ_NO).r == 0, "luz: rojo si cruzan, nada si esta apagada");
    e.m[0].tapa = 0; w.pausar(true);
    comprobar(luz(LUZ_SIEMPRE).r == 0 && luz(LUZ_SIEMPRE).g == 0, "luz: apagada en pausa");

    int falsos = 0, bien = 0;
    for (int i = 0; i < 20; i++) {
        azar.seed(100 + i);
        static Barrera b;
        b = Barrera();
        Mundo m;
        uint32_t t = 1000;
        b.calibrar(t);
        auto va = [&](double seg) {
            for (uint32_t fin = t + (uint32_t)(seg * 1000); t < fin; t += 5) {
                if (t % 25 == 0 && uniforme() > 0.1) { int8_t c[128]; int r = m.paquete(c, false); b.agregar(c, r, t); }
                if (t % 100 == 0) b.evaluar(t);
            }
        };
        va(60);
        falsos += b.cruces() + (b.estado() != Barrera::LIBRE);
        int c = b.cruces();
        m.tapa = 15; va(0.8); m.tapa = 0; va(2);
        bien += b.cruces() > c;
    }
    printf("Ahorro: %d fallos en reposo, detecta %d de 20 cruces\n", falsos, bien);
    comprobar(falsos == 0 && bien >= 17, "en ahorro sigue detectando");
}

int main()
{
    std::filesystem::create_directories("pruebas/salida");
    const int CASAS = 40;
    int falsos = 0, cerca = 0, cruza[3] = {0};
    const double TAPA[3] = {6, 10, 15};
    for (int i = 0; i < CASAS; i++) {
        azar.seed(i + 1);
        Mundo m;
        static Barrera b;
        b = Barrera();
        uint32_t t = 1000;
        b.calibrar(t);
        correr(b, m, t, 17);
        correr(b, m, t, 60);
        falsos += b.cruces();
        int c = b.cruces();
        correr(b, m, t, 20, 1.6);
        cerca += b.cruces() - c;
        correr(b, m, t, 3);
        for (int k = 0; k < 3; k++) {
            c = b.cruces();
            m.tapa = TAPA[k]; correr(b, m, t, 0.8, 1.6);
            m.tapa = 0; correr(b, m, t, 3);
            cruza[k] += b.cruces() > c;
        }
    }
    printf("Cruces falsos sin nadie: %d en %d minutos\n", falsos, CASAS);
    printf("Cruces falsos andando cerca: %d en %d pruebas de 20 s\n", cerca, CASAS);
    for (int k = 0; k < 3; k++) printf("Cruza tapando %.0f dB: detecta %d de %d\n", TAPA[k], cruza[k], CASAS);
    comprobar(falsos == 0, "sin cruces falsos con la linea libre");
    comprobar(cruza[2] >= CASAS * 0.9, "detecta un cruce claro");

    azar.seed(7);
    vista = Vista();
    vista.rssi = -48; vista.paquetes = 98; vista.visto = true;
    static Barrera b;
    Mundo m;
    for (auto &e : m.ecos) e[0] *= 0.4;
    uint32_t t = 1000;
    b.calibrar(t);
    b.evaluar(t);
    comprobar(b.estado() == Barrera::SIN_SENAL, "sin emisor dice que no hay senal");
    correr(b, m, t, 9);
    comprobar(b.estado() == Barrera::CALIBRANDO, "calibra al oir el emisor");
    correr(b, m, t, 12);
    comprobar(b.estado() == Barrera::LIBRE, "queda libre");
    correr(b, m, t, 4, 1.6);
    correr(b, m, t, 3);
    m.tapa = 12; correr(b, m, t, 1); m.tapa = 0; correr(b, m, t, 4);
    comprobar(b.cruces() == 1 && b.estado() == Barrera::LIBRE, "cuenta un cruce y vuelve a libre");
    m.tapa = 12; correr(b, m, t, 5);
    comprobar(b.cruces() == 2 && b.estado() == Barrera::CORTADA, "si se queda en la linea sigue avisando y cuenta uno");
    m.tapa = 0;
    t += 3000; b.evaluar(t);
    comprobar(b.estado() == Barrera::SIN_SENAL, "si se apaga el emisor lo dice");
    correr(b, m, t, 3);
    comprobar(b.estado() == Barrera::LIBRE, "al volver recuerda la calibracion");
    m.tapa = 12; correr(b, m, t, 17);
    comprobar(b.cortadaMucho(), "cortada mucho rato: sugiere calibrar");
    b.calibrar(t); correr(b, m, t, 17);
    comprobar(b.estado() == Barrera::LIBRE, "calibra con poca senal");
    m.tapa = 0; correr(b, m, t, 5);
    comprobar(b.estado() == Barrera::CALIBRANDO, "si acercan una placa, calibra sola");
    correr(b, m, t, 17);
    int antes = b.cruces();
    m.tapa = 12; correr(b, m, t, 1);
    comprobar(b.cruces() == antes + 1, "y vuelve a detectar cruces");
    comprobarDeriva();
    comprobarVigilante();
    comprobarAhorro();
    printf("%d fallos\n", fallos);
    return fallos;
}
