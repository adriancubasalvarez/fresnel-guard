/**
 * CYD de 2,8" (ESP32 sin PSRAM, pantalla SPI y táctil resistivo XPT2046):
 * ESP32-2432S028 y Freenove FNK0114F. Solo cambian el pin del rojo y el del
 * amplificador (ver platformio.ini). Horizontal, con el USB a la izquierda.
 */
#include <Arduino.h>
#include <algorithm>
#include "../franjas.h"
#include "../hardware.h"

#define TOQUE_SCLK 25
#define TOQUE_MOSI 32
#define TOQUE_MISO 39
#define TOQUE_CS 33
/* Medido tocando las esquinas de una FNK0114F, con la pantalla vertical */
#define TOQUE_X0 186
#define TOQUE_X1 3898
#define TOQUE_Y0 3796
#define TOQUE_Y1 136

class Pantalla : public lgfx::LGFX_Device {
    lgfx::Panel_ILI9341 ili;
    lgfx::Panel_ST7789 st;
    lgfx::Bus_SPI bus;
    lgfx::Light_PWM luz;

    void preparar(lgfx::Panel_LCD &panel, int giro)
    {
        panel.setBus(&bus);
        auto p = panel.config();
        p.pin_cs = 15; p.pin_rst = -1;
        p.panel_width = 240; p.panel_height = 320;
        p.offset_rotation = giro;
        p.bus_shared = false;
        panel.config(p);
        panel.setLight(&luz);
    }
public:
    Pantalla()
    {
        auto b = bus.config();
        b.spi_host = SPI2_HOST;
        b.freq_write = 40000000; b.freq_read = 16000000;
        b.pin_sclk = 14; b.pin_mosi = 13; b.pin_miso = 12; b.pin_dc = 2;
        bus.config(b);
        auto l = luz.config();
        l.pin_bl = 21; l.freq = 12000; l.pwm_channel = 7;
        luz.config(l);
        preparar(ili, 0);
        preparar(st, 2);
        setPanel(&ili);
    }
    /* Hay CYD con otro controlador: se distinguen por su identificación */
    void encender()
    {
        init();
        uint32_t id = ili.readCommand(0x04, 0, 4);
        bool es_st = (id & 0xFF) == 0x85;
        if (es_st) { setPanel(&st); init(); }
        Serial.printf("# pantalla %s (id %08lx)\n", es_st ? "ST7789" : "ILI9341", (unsigned long)id);
    }
};

static Pantalla lcd;
static Franjas lienzo;
static const uint8_t PIN_LED[3] = {PIN_ROJO, 16, 17};

bool placa_pantalla()
{
    lcd.encender();
    lcd.setBrightness(0);
    lcd.setRotation(1);
    return lienzo.crear();
}

void placa_iniciar()
{
    pinMode(TOQUE_SCLK, OUTPUT);
    pinMode(TOQUE_MOSI, OUTPUT);
    pinMode(TOQUE_MISO, INPUT);
    pinMode(TOQUE_CS, OUTPUT);
    digitalWrite(TOQUE_CS, HIGH);
    digitalWrite(TOQUE_SCLK, LOW);
    /* Canales 0 a 2; la luz de la pantalla usa el 7 */
    for (int i = 0; i < 3; i++) {
        ledcSetup(i, 5000, 8);
        ledcWrite(i, 256);
        ledcAttachPin(PIN_LED[i], i);
    }
}

void placa_brillo(uint8_t nivel) { lcd.setBrightness(nivel); }

void placa_error(const char *que)
{
    lcd.setBrightness(110);
    lcd.fillScreen(0);
    lcd.setFont(&fonts::DejaVu18);
    lcd.drawString(que, 10, 100);
}

void placa_pintar(const Vigilante &w, const Vista &v, uint32_t ahora)
{
    lienzo.pintar([&](lgfx::LGFXBase &g) { dibujar(g, w, v, ahora); },
                  [](int y, const lgfx::swap565_t *p) { lcd.pushImage(0, y, Franjas::ANCHO, Franjas::FILAS, p); });
}

/* El LED se enciende con nivel bajo: 256 es apagado */
void placa_luz(Color c)
{
    const uint8_t v[3] = {c.r, c.g, c.b};
    for (int i = 0; i < 3; i++) ledcWrite(i, v[i] == 255 ? 0 : 256 - v[i]);
}

/* ---------- Táctil, leído a mano por sus propios pines ---------- */

static uint8_t cambiar(uint8_t sale)
{
    uint8_t entra = 0;
    for (int i = 7; i >= 0; i--) {
        digitalWrite(TOQUE_MOSI, sale >> i & 1);
        delayMicroseconds(1);
        digitalWrite(TOQUE_SCLK, HIGH);
        delayMicroseconds(1);
        entra = entra << 1 | digitalRead(TOQUE_MISO);
        digitalWrite(TOQUE_SCLK, LOW);
    }
    return entra;
}

/* Siete lecturas de posición y presión, y la mediana de cada una */
bool placa_tocar(int &x, int &y)
{
    uint8_t d[57] = {0};
    for (int j = 0; j < 7; j++) {
        d[j * 8] = 0x91;                // Y
        d[j * 8 + 2] = 0xB1;            // Z1
        d[j * 8 + 4] = 0xD1;            // X
        d[j * 8 + 6] = 0xC1;            // Z2
    }
    d[56] = 0x80;                       // al final, a reposo
    digitalWrite(TOQUE_CS, LOW);
    for (uint8_t &b : d) b = cambiar(b);
    digitalWrite(TOQUE_CS, HIGH);

    int xs[7], ys[7], zs[7], nx = 0, ny = 0, nz = 0;
    for (int j = 0; j < 7; j++) {
        const uint8_t *v = d + j * 8;
        int a = (v[5] << 8 | v[6]) >> 3, b = (v[1] << 8 | v[2]) >> 3;
        int z = 0x3200 + b - a + (((v[3] << 8 | v[4]) - (v[7] << 8 | v[8])) >> 1);
        if (a > 128 && a <= 3968) xs[nx++] = a;
        if (b > 128 && b <= 3968) ys[ny++] = b;
        if (z > 0) zs[nz++] = z;
    }
    if (nx < 3 || ny < 3 || nz < 3) return false;
    std::sort(xs, xs + nx);
    std::sort(ys, ys + ny);
    std::sort(zs, zs + nz);
    if (zs[nz / 2] < 256) return false;
    x = constrain((ys[ny / 2] - TOQUE_Y0) * 319 / (TOQUE_Y1 - TOQUE_Y0), 0, 319);
    y = constrain(239 - (xs[nx / 2] - TOQUE_X0) * 239 / (TOQUE_X1 - TOQUE_X0), 0, 239);
    return true;
}
