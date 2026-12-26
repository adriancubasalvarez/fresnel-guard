#include "dibujo.h"
#include "../../include/version.h"
#include <cstdio>
#include <cstring>

static const uint32_t FONDO = 0x0B1016u, PANEL = 0x18222Du, BOTON = 0x2A3A4Au, GRIS = 0x8A9BADu,
                      BLANCO = 0xF2F6FAu, VERDE = 0x35D07Fu, NARANJA = 0xFFA726u, ROJO = 0xFF5252u, AZUL = 0x4FC3F7u,
                      VIOLETA = 0xB388FFu;
static const int FILAS = 7;             // del registro, por página
static const lgfx::IFont *const F12 = &fonts::DejaVu12, *const F18 = &fonts::DejaVu18, *const F24 = &fonts::DejaVu24;

static bool en = false;
static const char *t(const char *es, const char *ingles) { return en ? ingles : es; }

/* Estos tipos de letra no traen tildes: se escribe la letra y se le dibuja la
 * tilde encima */
static void texto(lgfx::LGFXBase &g, const char *s, int x, int y, const lgfx::IFont *f, uint32_t c,
                  lgfx::textdatum_t d = lgfx::top_left)
{
    static const char *const CON[] = {"á", "é", "í", "ó", "ú", "ñ", "Á", "É", "Í", "Ó", "Ú", "Ñ"};
    static const char SIN[] = "aeiounAEIOUN";
    char b[80];
    int donde[8], cual[8], n = 0, k = 0;
    while (*s && n < 79) {
        int i = 0;
        for (; i < 12; i++) if (strncmp(s, CON[i], 2) == 0) break;
        if (i < 12) {
            if (k < 8) { donde[k] = n; cual[k++] = i; }
            b[n++] = SIN[i];
            s += 2;
        } else b[n++] = *s++;
    }
    b[n] = 0;
    g.setFont(f);
    g.setTextColor(c);
    int ancho = g.textWidth(b), alto = g.fontHeight();
    if (d == lgfx::top_center || d == lgfx::middle_center) x -= ancho / 2;
    if (d == lgfx::top_right) x -= ancho;
    if (d == lgfx::middle_center) y -= alto / 2;
    g.setTextDatum(lgfx::top_left);
    g.drawString(b, x, y);
    int u = f == F12 ? 1 : 2;           // grosor
    for (int i = 0; i < k; i++) {
        char p[80], letra[2] = {b[donde[i]], 0};
        memcpy(p, b, donde[i]);
        p[donde[i]] = 0;
        int cx = x + g.textWidth(p) + g.textWidth(letra) / 2;
        bool mayus = cual[i] >= 6;
        int cy = y + (mayus ? -u - 1 : alto * 15 / 100);
        if (cual[i] == 2) {             // la i ya trae punto: la tilde sale de él
            for (int j = 0; j < 3; j++) g.fillRect(cx + j, y + alto * 15 / 100 + 1 - j, 1, 1, c);
            continue;
        }
        if (cual[i] % 6 == 5) g.fillRect(cx - 2 * u, cy, 4 * u, u, c);
        else for (int j = 0; j < u + 1; j++) g.drawLine(cx - u + j, cy + u, cx + u + j, cy - u, c);
    }
}

static void boton(lgfx::LGFXBase &g, int x, int y, int w, const char *s, uint32_t c = BLANCO)
{
    g.fillRoundRect(x, y, w, 30, 6, BOTON);
    texto(g, s, x + w / 2, y + 15, F12, c, lgfx::middle_center);
}

/* ---------- Dónde se toca ---------- */

static const int FILA0 = 32, PASO = 34;     // filas de los ajustes

Boton boton_en(int pantalla, int x, int y)
{
    if (y >= 200) {
        if (pantalla == PRINCIPAL) return x < 80 ? CALIBRAR : x < 160 ? PAUSA : x < 240 ? VER_REGISTRO : VER_AJUSTES;
        if (x < 107) return VOLVER;
        if (pantalla == AJUSTES) return x >= 213 ? VER_EMISOR : NINGUNO;
        if (pantalla == REGISTRO) return x < 213 ? MAS_REGISTRO : BORRAR;
        return NINGUNO;
    }
    if (pantalla == PRINCIPAL) return x < 110 && y < 36 ? SIGILO : NINGUNO;
    if (pantalla == EMISOR_REMOTO && x >= 165 && y >= FILA0) {
        int f = (y - FILA0) / PASO;
        return f == 0 ? LED : f == 1 ? AHORRO : f == 2 ? POTENCIA : f == 3 ? DORMIR : NINGUNO;
    }
    if (pantalla != AJUSTES || x < 165 || y < FILA0) return NINGUNO;
    switch ((y - FILA0) / PASO) {
    case 0: return IDIOMA;
    case 1: return VOLUMEN;
    case 2: return x < 238 ? MENOS : MAS;
    case 3: return BRILLO;
    case 4: return LUZ;
    }
    return NINGUNO;
}

int paginas(const Vigilante &w) { return std::max(1, (w.cuantos() + FILAS - 1) / FILAS); }

/* ---------- Pantallas ---------- */

static uint32_t color_de(int e) { return e == Barrera::CORTADA ? ROJO : e == Barrera::CERCA ? NARANJA : VERDE; }

static void tiempo(char *s, size_t n, uint32_t ms)
{
    uint32_t x = ms / 1000;
    const char *u = "s";
    if (x >= 3600) { x /= 3600; u = "h"; }
    else if (x >= 60) { x /= 60; u = "min"; }
    snprintf(s, n, "%lu %s", (unsigned long)x, u);
}

static void hace(char *s, size_t n, uint32_t ms)
{
    char x[16];
    tiempo(x, sizeof x, ms);
    snprintf(s, n, en ? "%s ago" : "hace %s", x);
}

static void principal(lgfx::LGFXBase &g, const Vigilante &w, const Vista &v, uint32_t ahora)
{
    const Barrera &b = w.linea[0];
    Barrera::Estado e = b.estado();
    bool corte = e == Barrera::CORTADA && !w.pausada();
    char s[64];
    if (corte && !v.sigilo) g.fillScreen(0x4A0E12u);
    g.fillRoundRect(4, 3, 76, 24, 6, v.sigilo ? VIOLETA : BOTON);
    texto(g, t("Sigilo", "Stealth"), 42, 15, F12, v.sigilo ? FONDO : BLANCO, lgfx::middle_center);
    snprintf(s, sizeof s, "%s%d paq/s   %d dBm", w.dosLineas() ? "A+B   " : "", v.paquetes, v.rssi);
    if (en) snprintf(s, sizeof s, "%s%d pkt/s   %d dBm", w.dosLineas() ? "A+B   " : "", v.paquetes, v.rssi);
    texto(g, s, 312, 8, F12, v.paquetes < (v.emisor.ahorro ? 20 : 50) && !w.pausada() ? NARANJA : GRIS, lgfx::top_right);

    uint32_t c = e == Barrera::SIN_SENAL ? NARANJA : e == Barrera::CALIBRANDO ? AZUL : color_de(e);
    if (w.pausada()) c = GRIS;
    g.fillCircle(24, 48, 8, c);
    g.fillCircle(296, 48, 8, c);
    if (corte) {
        g.fillRect(36, 46, 90, 4, c);
        g.fillRect(194, 46, 90, 4, c);
        g.fillCircle(160, 36, 7, BLANCO);
        g.fillRoundRect(152, 45, 16, 24, 6, BLANCO);
    } else if (e != Barrera::SIN_SENAL && !w.pausada()) {
        for (int x = 36 + (int)(ahora / 40 % 16); x < 278; x += 16) g.fillRect(x, 46, 8, 4, c);
    }

    const char *titulo = "", *linea = s;
    if (w.pausada()) {
        titulo = t("EN PAUSA", "PAUSED");
        linea = v.enlace == SIN_EMISOR ? t("No se oye el emisor", "Transmitter not heard")
              : v.dormir && v.enlace == APLICADO ? t("No avisa. El emisor duerme", "No alerts. Transmitter asleep")
                                     : t("No avisa ni apunta", "No alerts, no log");
    } else if (e == Barrera::SIN_SENAL) {
        titulo = t("SIN SEÑAL", "NO SIGNAL");
        linea = v.visto ? t("Se perdió el emisor", "Transmitter lost") : t("Enciende el emisor", "Turn on the transmitter");
    } else if (e == Barrera::CALIBRANDO) {
        titulo = b.detector().fase() == Detector::ESPERA ? t("APÁRTATE", "STEP AWAY") : t("MIDIENDO", "MEASURING");
        linea = b.detector().repitiendo() ? t("Hubo movimiento: repito", "Movement seen: trying again")
                                          : t("Deja la línea libre", "Keep the line clear");
    } else {
        snprintf(s, sizeof s, t("Caída %.1f dB (aviso %.1f)   Cruces %lu", "Drop %.1f dB (alert %.1f)   Crossings %lu"),
                 b.caida() > 0 ? b.caida() : 0.0f, b.umbral(), (unsigned long)w.total());
        titulo = e == Barrera::CORTADA ? t("ALGUIEN CRUZA", "SOMEONE CROSSING")
               : e == Barrera::CERCA ? t("MOVIMIENTO CERCA", "MOVEMENT NEARBY") : t("LIBRE", "CLEAR");
        {
            if (w.dosLineas() && w.cuantos() && ahora - w.evento(0).inicio < 4000) {
                Vigilante::Tipo k = w.evento(0).tipo;
                if (k == Vigilante::VIENE) { titulo = t("VIENE ALGUIEN", "SOMEONE COMING"); c = ROJO; }
                if (k == Vigilante::SE_VA) { titulo = t("SE VA", "LEAVING"); c = NARANJA; }
                if (k == Vigilante::LEJOS) { titulo = t("ALGUIEN LEJOS", "SOMEONE FAR"); c = NARANJA; }
            }
            if (b.cortadaMucho()) linea = t("Si has movido una placa, pulsa Calibrar", "If you moved a board, tap Calibrate");
        }
    }
    texto(g, titulo, 160, 88, F24, c, lgfx::middle_center);
    texto(g, linea, 160, 110, F12, BLANCO, lgfx::middle_center);
    if (e == Barrera::CALIBRANDO && !w.pausada()) {
        g.drawRect(60, 119, 200, 6, GRIS);
        g.fillRect(60, 119, (int)(200 * b.detector().progreso(ahora)), 6, AZUL);
    }

    /* Caída de la señal en los últimos 30 s; la línea es el umbral */
    const int X = 10, Y = 128, H = 70;
    const float TOPE = std::max(16.0f, b.umbral() * 1.3f);
    g.fillRect(X, Y, Vista::PUNTOS, H, PANEL);
    for (int i = 0; i < Vista::PUNTOS; i++) {
        int k = (v.pos + i) % Vista::PUNTOS;
        if (v.estado[k] < Barrera::LIBRE) continue;
        int h = 2 + (int)(std::max(0.0f, std::min(v.caida[k], TOPE)) / TOPE * (H - 2));
        g.drawFastVLine(X + i, Y + H - h, h, color_de(v.estado[k]));
    }
    int u = Y + H - 2 - (int)(b.umbral() / TOPE * (H - 2));
    for (int x = X; x < X + Vista::PUNTOS; x += 8) g.drawFastHLine(x, u, 4, BLANCO);

    boton(g, 4, 206, 74, t("Calibrar", "Calibrate"));
    boton(g, 83, 206, 74, w.pausada() ? t("Activar", "Resume") : t("Pausar", "Pause"), w.pausada() ? NARANJA : BLANCO);
    boton(g, 163, 206, 74, t("Registro", "Log"));
    boton(g, 242, 206, 74, t("Ajustes", "Settings"));
}

static void registro(lgfx::LGFXBase &g, const Vigilante &w, const Vista &v, uint32_t ahora)
{
    char s[64], h[24];
    texto(g, t("REGISTRO", "LOG"), 8, 5, F18, AZUL);
    tiempo(h, sizeof h, ahora - w.desde());
    snprintf(s, sizeof s, t("%lu cruces en %s", "%lu crossings in %s"), (unsigned long)w.total(), h);
    texto(g, s, 312, 8, F12, GRIS, lgfx::top_right);
    if (!w.cuantos()) texto(g, t("Todavía no ha cruzado nadie", "Nobody has crossed yet"), 160, 110, F12, GRIS, lgfx::middle_center);
    for (int i = 0; i < FILAS; i++) {
        int k = v.pagina * FILAS + i;
        if (k >= w.cuantos()) break;
        const Vigilante::Evento &e = w.evento(k);
        int y = 32 + i * 24;
        if (i % 2 == 0) g.fillRect(4, y - 4, 312, 24, PANEL);
        const char *q = "";
        uint32_t c = ROJO;
        switch (e.tipo) {
        case Vigilante::CRUCE: q = t("Cruce", "Crossing"); break;
        case Vigilante::CERCA: q = t("En la puerta", "At the door"); c = NARANJA; break;
        case Vigilante::LEJOS: q = t("Pasa de largo", "Passing by"); c = GRIS; break;
        case Vigilante::VIENE: q = t("Viene", "Coming"); break;
        case Vigilante::SE_VA: q = t("Se va", "Leaving"); c = NARANJA; break;
        case Vigilante::PERDIDO: q = t("Sin emisor", "Signal lost"); c = AZUL; break;
        }
        if (e.tipo != Vigilante::PERDIDO) {
            snprintf(s, sizeof s, "%lu", (unsigned long)e.numero);
            texto(g, s, 10, y, F12, GRIS);
            snprintf(s, sizeof s, e.dura < 9950 ? "%.1f s  %.0f dB" : "%.0f s  %.0f dB", e.dura / 1000.0f, e.db);
            texto(g, s, 312, y, F12, GRIS, lgfx::top_right);
        }
        texto(g, q, 36, y, F12, c);
        hace(h, sizeof h, ahora - e.inicio);
        texto(g, h, 142, y, F12, BLANCO);
    }
    boton(g, 4, 206, 98, t("Volver", "Back"));
    snprintf(s, sizeof s, t("Más (%d/%d)", "More (%d/%d)"), v.pagina + 1, paginas(w));
    boton(g, 111, 206, 98, s, paginas(w) > 1 ? BLANCO : GRIS);
    boton(g, 218, 206, 98, v.confirmar ? t("Sí, borrar", "Yes, clear") : t("Borrar todo", "Clear all"), v.confirmar ? ROJO : BLANCO);
}

static void ajustes(lgfx::LGFXBase &g, const Vigilante &w, const Vista &v)
{
    char s[24];
    texto(g, t("AJUSTES", "SETTINGS"), 8, 5, F18, AZUL);
    texto(g, "Fresnel Guard v" VERSION, 312, 8, F12, GRIS, lgfx::top_right);
    const char *n[5] = {t("Idioma", "Language"), t("Sonido", "Sound"), t("Sensibilidad", "Sensitivity"),
                        t("Brillo pantalla y luz", "Screen/light level"), t("Luz de color", "Colour light")};
    const char *vol[4] = {t("Mudo", "Mute"), t("Bajo", "Low"), t("Medio", "Medium"), t("Alto", "High")};
    for (int i = 0; i < 5; i++) texto(g, n[i], 10, FILA0 + i * PASO + 9, F12, BLANCO);
    boton(g, 170, FILA0, 142, t("Español", "English"));
    const char *sig = t("Sigilo", "Stealth");
    boton(g, 170, FILA0 + PASO, 142, v.sigilo ? sig : vol[v.volumen], v.sigilo ? VIOLETA : v.volumen ? VERDE : GRIS);
    boton(g, 170, FILA0 + 2 * PASO, 42, "-");
    boton(g, 270, FILA0 + 2 * PASO, 42, "+");
    snprintf(s, sizeof s, t("%d de 5", "%d of 5"), w.linea[0].sensibilidad());
    texto(g, s, 241, FILA0 + 2 * PASO + 15, F12, BLANCO, lgfx::middle_center);
    boton(g, 170, FILA0 + 3 * PASO, 142, v.sigilo ? sig : vol[v.brillo + 1], v.sigilo ? VIOLETA : BLANCO);
    boton(g, 170, FILA0 + 4 * PASO, 142, v.sigilo ? sig : v.luz == LUZ_NO ? t("No", "Off") : v.luz == LUZ_AVISOS ? t("Solo avisos", "Alerts only") : t("Siempre", "Always"),
          v.sigilo ? VIOLETA : v.luz ? VERDE : GRIS);
    boton(g, 4, 206, 98, t("Volver", "Back"));
    boton(g, 218, 206, 98, t("Emisor", "Transmitter"));
}

static void emisor(lgfx::LGFXBase &g, const Vista &v)
{
    texto(g, t("EMISOR", "TRANSMITTER"), 8, 5, F18, AZUL);
    const char *pot[3] = {t("Baja", "Low"), t("Media", "Medium"), t("Alta", "High")};
    const char *n[4] = {t("Luz azul", "Blue light"), t("Ahorro de energía", "Power saving"), t("Potencia de señal", "Signal power"), t("Dormir en pausa", "Sleep when paused")};
    for (int i = 0; i < 4; i++) texto(g, n[i], 10, FILA0 + i * PASO + 9, F12, BLANCO);
    boton(g, 170, FILA0, 142, v.sigilo ? t("Sigilo", "Stealth") : v.emisor.led ? t("Sí", "On") : t("No", "Off"),
          v.sigilo ? VIOLETA : v.emisor.led ? VERDE : GRIS);
    boton(g, 170, FILA0 + PASO, 142, v.emisor.ahorro ? t("Sí", "On") : t("No", "Off"), v.emisor.ahorro ? VERDE : GRIS);
    boton(g, 170, FILA0 + 2 * PASO, 142, pot[v.emisor.potencia]);
    boton(g, 170, FILA0 + 3 * PASO, 142, v.dormir ? t("Sí", "On") : t("No", "Off"), v.dormir ? VERDE : GRIS);
    const char *s = "";
    uint32_t c = GRIS;
    switch (v.enlace) {
    case SIN_EMISOR: s = t("No se oye el emisor", "Transmitter not heard"); c = NARANJA; break;
    case ANTIGUO: s = t("Actualiza el emisor por USB", "Update the transmitter over USB"); c = NARANJA; break;
    case ENVIANDO: s = t("Enviando...", "Sending..."); c = AZUL; break;
    case APLICADO: s = t("El emisor lo ha confirmado", "Confirmed by the transmitter"); c = VERDE; break;
    }
    texto(g, s, 160, 176, F12, c, lgfx::middle_center);
    texto(g, v.dormir ? t("Dormido, una powerbank puede apagarse", "Asleep, a power bank may switch off") : t("En pausa, el emisor sigue encendido", "When paused, the transmitter stays on"), 160, 193, F12, v.dormir ? NARANJA : GRIS, lgfx::middle_center);
    boton(g, 4, 206, 98, t("Volver", "Back"));
}

void dibujar(lgfx::LGFXBase &g, const Vigilante &w, const Vista &v, uint32_t ahora)
{
    en = v.ingles;
    g.fillScreen(FONDO);
    if (v.pantalla == REGISTRO) registro(g, w, v, ahora);
    else if (v.pantalla == AJUSTES) ajustes(g, w, v);
    else if (v.pantalla == EMISOR_REMOTO) emisor(g, v);
    else principal(g, w, v, ahora);
}
