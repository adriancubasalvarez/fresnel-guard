/**
 * Barrera WiFi: receptor en la Freenove FNK0104 (ESP32-S3).
 *
 * Escucha los paquetes del emisor y avisa cuando alguien corta la línea entre
 * las dos antenas. No se conecta a ninguna red.
 */
#include <Arduino.h>
#include <Preferences.h>
#include <WiFi.h>
#include <Wire.h>
#include <esp_now.h>
#include <esp_wifi.h>

#include "../../include/enlace.h"
#include "dibujo.h"
#include "sonido.h"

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

struct Paquete { int8_t csi[Detector::BYTES_CSI]; int8_t rssi; uint8_t linea; };

static Pantalla lcd;
static LGFX_Sprite lienzo(&lcd);
static Vigilante vigilante;
static Vista vista;
static Preferences ajustes;
static QueueHandle_t cola;
/* Un emisor por línea */
static uint8_t emisor[2][6];
static volatile bool conocido[2] = {false, false};
static volatile uint32_t ultimo[2] = {0, 0}, recibidos = 0;
static Config tiene[2];                 // la que dice tener cada emisor
static volatile bool moderno[2] = {false, false};
static uint32_t numero[2] = {0, 0};
static volatile bool reinicio[2] = {false, false};

/* ---------- Radio (las dos se ejecutan en la tarea del WiFi) ---------- */

static void al_llegar(const uint8_t *mac, const uint8_t *datos, int n)
{
    PaqueteBarrera p;
    if (n != sizeof p && n != LARGO_ANTIGUO) return;
    memcpy(&p, datos, n);
    if (p.marca != MARCA_BARRERA || p.emisor < 1 || p.emisor > 2) return;
    int k = p.emisor - 1;
    /* Se queda con el primero que oye; acepta otro si ese calla 5 s */
    if (!conocido[k] || (memcmp(mac, emisor[k], 6) != 0 && millis() - ultimo[k] > 5000)) {
        memcpy(emisor[k], mac, 6);
        conocido[k] = true;
    }
    if (memcmp(mac, emisor[k], 6) == 0) {
        /* La cuenta vuelve a empezar: lo han apagado y encendido, y es
         * probable que también lo hayan cambiado de sitio */
        if (p.numero < numero[k]) reinicio[k] = true;
        numero[k] = p.numero;
        ultimo[k] = millis();
        moderno[k] = n == sizeof p;
        if (moderno[k]) tiene[k] = p.config;
        if (k == 0) recibidos++;
    }
}

static void al_medir(void *, wifi_csi_info_t *info)
{
    if (!info || !info->buf || info->len < Detector::BYTES_CSI) return;
    for (int k = 0; k < 2; k++) {
        if (!conocido[k] || memcmp(info->mac, emisor[k], 6) != 0) continue;
        Paquete p;
        memcpy(p.csi, info->buf, sizeof p.csi);
        p.rssi = info->rx_ctrl.rssi;
        p.linea = k;
        xQueueSend(cola, &p, 0);
        return;
    }
}

static const uint8_t TODOS[6] = {255, 255, 255, 255, 255, 255};

/* Repite la orden hasta que los emisores confirman que la tienen */
static void mandar(uint32_t ahora)
{
    static uint32_t antes = 0;
    static Config vieja[2];
    static bool hayVieja[2] = {false, false};
    vista.emisor.reposo = vista.dormir && vigilante.pausada();
    Config quiere = vista.emisor;
    if (vista.sigilo) quiere.led = 0;
    int peor = APLICADO;
    for (int k = 0; k < 2; k++) {
        bool oido = conocido[k] && ahora - ultimo[k] < 4000;
        if (!oido) { if (k == 0) peor = SIN_EMISOR; continue; }
        if (!moderno[k]) { if (peor == APLICADO) peor = ANTIGUO; continue; }
        Config c = tiene[k];
        if (!(c == quiere) && peor != SIN_EMISOR) peor = ENVIANDO;
        /* Con otra potencia u otro ritmo, la referencia anterior no vale */
        if (hayVieja[k] && (c.potencia != vieja[k].potencia || c.ahorro != vieja[k].ahorro)) vigilante.linea[k].calibrar(ahora);
        if (!hayVieja[k] || !(c == vieja[k]))
            Serial.printf("# emisor %d: led %d, ahorro %d, potencia %d, reposo %d\n", k + 1, c.led, c.ahorro, c.potencia, c.reposo);
        vieja[k] = c;
        hayVieja[k] = true;
    }
    vista.enlace = peor;
    if ((peor == ENVIANDO || peor == SIN_EMISOR) && ahora - antes >= 15) {
        antes = ahora;
        Orden o = {MARCA_ORDEN, quiere};
        esp_now_send(TODOS, (const uint8_t *)&o, sizeof o);
    }
}

static bool iniciar_radio()
{
    esp_now_peer_info_t todos = {};
    memcpy(todos.peer_addr, TODOS, 6);
    todos.channel = CANAL_WIFI;
    todos.ifidx = WIFI_IF_STA;
    WiFi.persistent(false);
    WiFi.mode(WIFI_STA);
    esp_wifi_set_ps(WIFI_PS_NONE);
    wifi_csi_config_t c = {};
    c.lltf_en = true;
    c.ltf_merge_en = true;
    return esp_wifi_set_bandwidth(WIFI_IF_STA, WIFI_BW_HT20) == ESP_OK
        && esp_wifi_set_promiscuous(true) == ESP_OK
        && esp_wifi_set_channel(CANAL_WIFI, WIFI_SECOND_CHAN_NONE) == ESP_OK
        && esp_now_init() == ESP_OK
        && esp_now_register_recv_cb(al_llegar) == ESP_OK
        && esp_now_add_peer(&todos) == ESP_OK
        && esp_wifi_set_csi_config(&c) == ESP_OK
        && esp_wifi_set_csi_rx_cb(al_medir, nullptr) == ESP_OK
        && esp_wifi_set_csi(true) == ESP_OK;
}

/* ---------- Táctil FT6336 ---------- */

static bool tocar(int &x, int &y)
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

/* Pone el brillo y el volumen que tocan según los ajustes y el sigilo */
static void aplicar()
{
    static const uint8_t NIVEL[3] = {40, 110, 200};
    lcd.setBrightness(vista.sigilo ? 8 : NIVEL[vista.brillo]);
    sonido_volumen(vista.sigilo ? 0 : vista.volumen);
}

static void pulsar(Boton b, uint32_t ahora)
{
    bool confirmado = vista.confirmar;
    vista.confirmar = false;
    int s = vigilante.linea[0].sensibilidad();
    /* En sigilo no se puede encender nada sin querer */
    if (vista.sigilo && (b == VOLUMEN || b == BRILLO || b == LUZ || b == LED)) return;
    switch (b) {
    case CALIBRAR: vigilante.calibrar(ahora); break;
    case PAUSA: vigilante.pausar(!vigilante.pausada()); break;
    case SIGILO: vista.sigilo = !vista.sigilo; ajustes.putBool("sigilo", vista.sigilo); aplicar(); break;
    case VER_REGISTRO: vista.pantalla = REGISTRO; vista.pagina = 0; break;
    case VER_AJUSTES: vista.pantalla = AJUSTES; break;
    case VOLVER: vista.pantalla = vista.pantalla == EMISOR_REMOTO ? AJUSTES : PRINCIPAL; break;
    case VER_EMISOR: vista.pantalla = EMISOR_REMOTO; break;
    case LED: vista.emisor.led = !vista.emisor.led; ajustes.putUChar("e_led", vista.emisor.led); break;
    case AHORRO: vista.emisor.ahorro = !vista.emisor.ahorro; ajustes.putUChar("e_ahorro", vista.emisor.ahorro); break;
    case POTENCIA: vista.emisor.potencia = (vista.emisor.potencia + 1) % 3; ajustes.putUChar("e_potencia", vista.emisor.potencia); break;
    case DORMIR: vista.dormir = !vista.dormir; ajustes.putBool("e_dormir", vista.dormir); break;
    case MAS_REGISTRO: vista.pagina = (vista.pagina + 1) % paginas(vigilante); break;
    case BORRAR:
        if (confirmado) { vigilante.borrar(ahora); vista.pagina = 0; }
        else vista.confirmar = true;
        break;
    case IDIOMA: vista.ingles = !vista.ingles; ajustes.putBool("ingles", vista.ingles); break;
    case VOLUMEN:
        vista.volumen = (vista.volumen + 1) % 4;
        ajustes.putInt("volumen", vista.volumen);
        aplicar();
        sonido_avisar(true);            // para oír cómo suena
        break;
    case MENOS:
    case MAS:
        vigilante.sensibilidad(s + (b == MAS ? 1 : -1));
        ajustes.putInt("sens", vigilante.linea[0].sensibilidad());
        break;
    case BRILLO: vista.brillo = (vista.brillo + 1) % 3; ajustes.putInt("brillo", vista.brillo); aplicar(); break;
    case LUZ: vista.luz = (vista.luz + 1) % NUM_LUZ; ajustes.putInt("luz_modo", vista.luz); break;
    default: break;
    }
}

static void atender_tactil(uint32_t ahora)
{
    static bool antes = false;
    int x, y;
    bool toca = tocar(x, y);
    if (toca && !antes) pulsar(boton_en(vista.pantalla, x, y), ahora);
    antes = toca;
}

/* Solo se manda al LED cuando cambia: cada envío ocupa un momento */
static void atender_luz(uint32_t ahora)
{
    static Color antes = {0, 0, 0};
    Color c = color_luz(vigilante, vista.sigilo ? LUZ_NO : vista.luz, vista.brillo, ahora);
    if (memcmp(&c, &antes, sizeof c) == 0) return;
    antes = c;
    neopixelWrite(PIN_LED_RGB, c.r, c.g, c.b);
}

/* Una letra por USB hace lo mismo que el botón */
static void atender_usb(uint32_t ahora)
{
    while (Serial.available()) {
        switch (Serial.read()) {
        case 'c': pulsar(CALIBRAR, ahora); Serial.println("# calibrando"); break;
        case 'p': pulsar(PAUSA, ahora); Serial.printf("# pausa %d\n", vigilante.pausada()); break;
        case 'i': pulsar(IDIOMA, ahora); Serial.printf("# ingles %d\n", vista.ingles); break;
        case 'b': vigilante.borrar(ahora); vista.pagina = 0; Serial.println("# registro borrado"); break;
        case 'l':
            Serial.println("# numero,tipo,hace_ms,dura_ms,db (0 cruce, 1 cerca, 2 lejos, 3 viene, 4 se va, 5 emisor perdido)");
            for (int i = 0; i < vigilante.cuantos(); i++) {
                const Vigilante::Evento &e = vigilante.evento(i);
                Serial.printf("# %lu,%d,%lu,%lu,%.1f\n", (unsigned long)e.numero, (int)e.tipo,
                              (unsigned long)(ahora - e.inicio), (unsigned long)e.dura, e.db);
            }
            break;
        case 's': pulsar(SIGILO, ahora); Serial.printf("# sigilo %d\n", vista.sigilo); break;
        case 'e': pulsar(LED, ahora); Serial.printf("# led del emisor %d\n", vista.emisor.led); break;
        case 'a': pulsar(AHORRO, ahora); Serial.printf("# ahorro del emisor %d\n", vista.emisor.ahorro); break;
        case 'w': pulsar(POTENCIA, ahora); Serial.printf("# potencia del emisor %d\n", vista.emisor.potencia); break;
        case 'd': pulsar(DORMIR, ahora); Serial.printf("# dormir en pausa %d\n", vista.dormir); break;
        case '?': Serial.println("# c calibrar, p pausa, s sigilo, e led, a ahorro, w potencia, d dormir en pausa, i idioma, l ver registro, b borrar registro"); break;
        }
    }
}

/* ---------- Programa ---------- */

static void parar(const char *que)
{
    lcd.setBrightness(110);
    Serial.printf("# ERROR: %s\n", que);
    lcd.fillScreen(0);
    lcd.setFont(&fonts::DejaVu18);
    lcd.drawString(que, 10, 100);
    while (true) delay(1000);
}

void setup()
{
    Serial.begin(115200);
    /* Que no se frene sin ordenador. Nunca 0: la librería (HWCDC 2.0.17) le
     * resta 1 y se queda esperando hasta que alguien abre el puerto */
    Serial.setTxTimeoutMs(1);
    lcd.init();
    lcd.setBrightness(0);               // hasta saber si está en sigilo
    lcd.setRotation(1);
    lienzo.setPsram(true);
    lienzo.setColorDepth(16);
    if (!lienzo.createSprite(320, 240)) parar("Falta memoria PSRAM");
    pinMode(PIN_TOUCH_RST, OUTPUT);
    digitalWrite(PIN_TOUCH_RST, LOW);
    delay(10);
    digitalWrite(PIN_TOUCH_RST, HIGH);
    delay(300);
    Wire.begin(PIN_SDA, PIN_SCL, 400000);

    ajustes.begin("barrera");
    vigilante.sensibilidad(ajustes.getInt("sens", 3));
    vista.volumen = constrain(ajustes.getInt("volumen", 2), 0, 3);
    vista.brillo = constrain(ajustes.getInt("brillo", 2), 0, 2);
    vista.ingles = ajustes.getBool("ingles", false);
    vista.luz = constrain(ajustes.getInt("luz_modo", LUZ_AVISOS), 0, NUM_LUZ - 1);
    vista.emisor.led = ajustes.getUChar("e_led", 1) != 0;
    vista.dormir = ajustes.getBool("e_dormir", false);
    vista.emisor.ahorro = ajustes.getUChar("e_ahorro", 0) != 0;
    vista.emisor.potencia = min<uint8_t>(2, ajustes.getUChar("e_potencia", 2));
    vista.sigilo = ajustes.getBool("sigilo", false);
    neopixelWrite(PIN_LED_RGB, 0, 0, 0);
    bool suena = sonido_iniciar();
    aplicar();
    cola = xQueueCreate(64, sizeof(Paquete));
    if (!cola || !iniciar_radio()) parar("Fallo la radio");
    vigilante.calibrar(millis());
    vigilante.borrar(millis());
    Serial.printf("# Barrera: canal %d, sonido %s\n", CANAL_WIFI, suena ? "bien" : "FALLA");
    Serial.println("# ms,caida_db,umbral_db,nivel_mov,paq_s,csi_s,rssi,estado,cruces,estado2,enlace   (? = ayuda)");
}

void loop()
{
    static uint32_t tMedida = millis(), tDibujo = 0, tSegundo = 0, antes = 0;
    static int csi = 0, csiSeg = 0;
    uint32_t ahora = millis();

    Paquete p;
    while (xQueueReceive(cola, &p, 0) == pdTRUE) {
        if (p.linea == 0) csi++;
        if (p.linea == 0) vista.rssi = p.rssi;
        vigilante.linea[p.linea].agregar(p.csi, p.rssi, ahora);
    }
    mandar(ahora);
    for (int k = 0; k < 2; k++) {
        if (!reinicio[k]) continue;
        reinicio[k] = false;
        vigilante.linea[k].calibrar(ahora);
        Serial.printf("# el emisor %d se ha encendido de nuevo: calibro\n", k + 1);
    }
    if (ahora - tSegundo >= 1000) {
        tSegundo = ahora;
        uint32_t r = recibidos;
        vista.paquetes = r - antes;
        antes = r;
        csiSeg = csi;
        csi = 0;
        vista.visto = conocido[0];
    }
    if (ahora - tMedida >= 100) {
        tMedida += 100;
        if (ahora - tMedida > 500) tMedida = ahora;
        Vigilante::Aviso a = vigilante.evaluar(ahora);
        if (a != Vigilante::NADA) sonido_avisar(a == Vigilante::FUERTE);
        const Barrera &b = vigilante.linea[0];
        vista.punto(b);
        atender_tactil(ahora);
        atender_usb(ahora);
        Serial.printf("%lu,%.1f,%.1f,%.2f,%d,%d,%d,%d,%lu,%d,%d\n", (unsigned long)ahora, b.caida(), b.umbral(),
                      b.detector().nivel(), vista.paquetes, csiSeg, vista.rssi, (int)b.estado(),
                      (unsigned long)vigilante.total(), (int)vigilante.linea[1].estado(), vista.enlace);
    }
    atender_luz(ahora);
    if (ahora - tDibujo >= 66) {
        tDibujo = ahora;
        dibujar(lienzo, vigilante, vista, ahora);
        lienzo.pushSprite(0, 0);
    }
    delay(2);
}
