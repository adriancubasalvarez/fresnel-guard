/** Freenove FNK0104 (ESP32-S3 con PSRAM, táctil capacitivo). */
#include <Arduino.h>
#include <Wire.h>
#include "hardware.h"

/* Pines comprobados en Radio Mundial */
#define PIN_SDA 16
#define PIN_SCL 15
#define PIN_TOUCH_RST 18
#define PIN_LED_RGB 42

class Pantalla : public lgfx::LGFX_Device {
    lgfx::Panel_ILI9341 panel;
    lgfx::Bus_SPI bus;
    lgfx::Light_PWM luz;
public:
    Pantalla()
    {
        auto b = bus.config();
        b.spi_host = SPI2_HOST;
        b.freq_write = 40000000;
        b.pin_sclk = 12; b.pin_mosi = 11; b.pin_miso = 13; b.pin_dc = 46;
        bus.config(b);
        panel.setBus(&bus);
        auto p = panel.config();
        p.pin_cs = 10; p.pin_rst = -1;
        p.panel_width = 240; p.panel_height = 320;
        p.invert = true; p.bus_shared = false;
        panel.config(p);
        auto l = luz.config();
        l.pin_bl = 45; l.freq = 12000; l.pwm_channel = 7;
        luz.config(l);
        panel.setLight(&luz);
        setPanel(&panel);
    }
};

static Pantalla lcd;
static LGFX_Sprite lienzo(&lcd);

bool placa_pantalla()
{
    lcd.init();
    lcd.setBrightness(0);
    lcd.setRotation(1);
    lienzo.setPsram(true);
    lienzo.setColorDepth(16);
    return lienzo.createSprite(320, 240) != nullptr;
}

void placa_iniciar()
{
    pinMode(PIN_TOUCH_RST, OUTPUT);
    digitalWrite(PIN_TOUCH_RST, LOW);
    delay(10);
    digitalWrite(PIN_TOUCH_RST, HIGH);
    delay(300);
    Wire.begin(PIN_SDA, PIN_SCL, 400000);
    neopixelWrite(PIN_LED_RGB, 0, 0, 0);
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
    dibujar(lienzo, w, v, ahora);
    lienzo.pushSprite(0, 0);
}

void placa_luz(Color c) { neopixelWrite(PIN_LED_RGB, c.r, c.g, c.b); }

/* ---------- Táctil FT6336 ---------- */

bool placa_tocar(int &x, int &y)
{
    uint8_t d[5];
    Wire.beginTransmission(0x38);
    Wire.write(0x02);
    if (Wire.endTransmission(false) != 0 || Wire.requestFrom(0x38, 5) != 5) return false;
    for (uint8_t &b : d) b = Wire.read();
    int dedos = d[0] & 0x0F;
    if (dedos == 0 || dedos > 2) return false;
    int px = (d[1] & 0x0F) << 8 | d[2], py = (d[3] & 0x0F) << 8 | d[4];
    /* Giro y corrección medidos en la placa para Radio Mundial */
    x = constrain(((319 - py) * 1132 - 25100) / 1000, 0, 319);
    y = constrain((px * 1174 - 26700) / 1000, 0, 239);
    return true;
}
