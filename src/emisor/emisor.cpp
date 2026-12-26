/**
 * Barrera WiFi: emisor. Manda paquetes numerados a la Freenove y obedece sus
 * órdenes (LED, ahorro, potencia y reposo). No se conecta a ninguna red ni
 * lleva contraseñas. No hace ningún sonido.
 */
#include <Arduino.h>
#include <Preferences.h>
#include <WiFi.h>
#include <esp_now.h>
#include <esp_sleep.h>
#include <esp_wifi.h>
#include "../../include/enlace.h"

#ifndef EMISOR
#define EMISOR 1
#endif

static const uint8_t TODOS[6] = {255, 255, 255, 255, 255, 255};
static const int8_t POTENCIA[3] = {20, 44, 78};     // 5, 11 y 19,5 dBm
static Config config = {1, 0, 2, 0};
static Config pedida;
static volatile bool hayOrden = false;
static uint32_t numero = 0, fallos = 0;
static Preferences ajustes;

static void al_llegar(const uint8_t *, const uint8_t *datos, int n)
{
    Orden o;
    if (n != sizeof o || hayOrden) return;
    memcpy(&o, datos, sizeof o);
    if (o.marca != MARCA_ORDEN || o.config.potencia > 2) return;
    pedida = o.config;
    hayOrden = true;
}

static bool encender_radio()
{
    esp_now_peer_info_t p = {};
    memcpy(p.peer_addr, TODOS, 6);
    p.channel = CANAL_WIFI;
    p.ifidx = WIFI_IF_STA;
    return esp_wifi_start() == ESP_OK
        && esp_wifi_set_ps(WIFI_PS_NONE) == ESP_OK
        && esp_wifi_set_bandwidth(WIFI_IF_STA, WIFI_BW_HT20) == ESP_OK
        && esp_wifi_set_channel(CANAL_WIFI, WIFI_SECOND_CHAN_NONE) == ESP_OK
        && esp_wifi_set_max_tx_power(POTENCIA[config.potencia]) == ESP_OK
        && esp_now_init() == ESP_OK
        /* A la velocidad de fábrica (1 Mbps) los paquetes no traen CSI */
        && esp_wifi_config_espnow_rate(WIFI_IF_STA, WIFI_PHY_RATE_MCS0_LGI) == ESP_OK
        && esp_now_register_recv_cb(al_llegar) == ESP_OK
        && esp_now_add_peer(&p) == ESP_OK;
}

static void apagar_radio()
{
    esp_now_deinit();
    esp_wifi_stop();
}

static void emitir()
{
    PaqueteBarrera p = {MARCA_BARRERA, EMISOR, ++numero, config};
    if (esp_now_send(TODOS, (const uint8_t *)&p, sizeof p) != ESP_OK) fallos++;
}

static void led(bool e)
{
#ifdef PIN_LED
    digitalWrite(PIN_LED, e && config.led && !config.reposo);
#endif
}

static void obedecer()
{
    if (!hayOrden) return;
    Config c = pedida;
    hayOrden = false;
    if (c == config) return;
    config = c;
    esp_wifi_set_max_tx_power(POTENCIA[config.potencia]);
    led(false);
    /* El reposo no se guarda: al encenderlo, siempre vigila */
    ajustes.putUChar("led", config.led);
    ajustes.putUChar("ahorro", config.ahorro);
    ajustes.putUChar("potencia", config.potencia);
    Serial.printf("Orden: led %d, ahorro %d, potencia %d, reposo %d\n", config.led, config.ahorro, config.potencia, config.reposo);
}

void setup()
{
    Serial.begin(115200);
#ifdef PIN_LED
    pinMode(PIN_LED, OUTPUT);
#endif
    ajustes.begin("emisor");
    config.led = ajustes.getUChar("led", 1);
    config.ahorro = ajustes.getUChar("ahorro", 0);
    config.potencia = min<uint8_t>(2, ajustes.getUChar("potencia", 2));
    setCpuFrequencyMhz(80);             // de sobra para esto, y gasta menos
    WiFi.persistent(false);
    WiFi.mode(WIFI_STA);
    if (!encender_radio()) {
        Serial.println("ERROR: la radio no arranca; reinicio");
        delay(2000);
        ESP.restart();
    }
}

static void reposar()
{
    Serial.flush();
    apagar_radio();
    esp_sleep_enable_timer_wakeup((uint64_t)(MS_REPOSO - 100) * 1000);
    esp_light_sleep_start();
    if (!encender_radio()) ESP.restart();
    /* Saluda y escucha un momento por si hay que volver a vigilar */
    for (int i = 0; i < 3 && !hayOrden; i++) {
        emitir();
        delay(20);
    }
}

void loop()
{
    static TickType_t reloj = xTaskGetTickCount();
    static uint32_t aviso = 0;
    obedecer();
    if (config.reposo) {
        reposar();
        reloj = xTaskGetTickCount();
        return;
    }
    emitir();
    led(millis() % 1000 < 100);         // un destello por segundo
    if (millis() - aviso >= 1000) {
        aviso = millis();
        Serial.printf("Barrera: emisor %d, canal %d, enviados %lu, fallos %lu\n", EMISOR, CANAL_WIFI,
                      (unsigned long)numero, (unsigned long)fallos);
    }
    vTaskDelayUntil(&reloj, pdMS_TO_TICKS(config.ahorro ? MS_AHORRO : MS_NORMAL));
}
