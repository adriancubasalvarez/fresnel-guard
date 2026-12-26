#include "sonido.h"
#include <Arduino.h>
#include <driver/i2s.h>
#include "es8311.h"

#define PIN_AUDIO_EN 1      // amplificador, activo a nivel bajo
static const int FS = 16000;
static TaskHandle_t tarea = nullptr;
static es8311_handle_t codec = nullptr;
static int volumen = 2;

static void escribir(float hz, int ms)
{
    int16_t b[320];
    size_t n;
    int total = FS * ms / 1000;
    for (int i = 0; i < total;) {
        int k = 0;
        for (; k < 160 && i < total; k++, i++) {
            float borde = min(1.0f, min(i, total - i) / 80.0f);     // sin chasquidos
            int16_t m = hz > 0 ? (int16_t)(9000 * borde * sinf(6.2831853f * hz * i / FS)) : 0;
            b[2 * k] = b[2 * k + 1] = m;
        }
        i2s_write(I2S_NUM_0, b, k * 4, &n, portMAX_DELAY);
    }
}

static void pitar(void *)
{
    while (true) {
        uint32_t veces = 0;
        xTaskNotifyWait(0, UINT32_MAX, &veces, portMAX_DELAY);
        digitalWrite(PIN_AUDIO_EN, LOW);
        escribir(0, 20);
        for (int i = 0; i < (int)veces; i++) {
            escribir(veces > 1 ? 1800 : 900, 90);
            escribir(0, 60);
        }
        escribir(0, 120);           // que salga todo antes de apagar
        digitalWrite(PIN_AUDIO_EN, HIGH);
    }
}

bool sonido_iniciar()
{
    pinMode(PIN_AUDIO_EN, OUTPUT);
    digitalWrite(PIN_AUDIO_EN, HIGH);
    i2s_config_t c = {};
    c.mode = (i2s_mode_t)(I2S_MODE_MASTER | I2S_MODE_TX);
    c.sample_rate = FS;
    c.bits_per_sample = I2S_BITS_PER_SAMPLE_16BIT;
    c.channel_format = I2S_CHANNEL_FMT_RIGHT_LEFT;
    c.communication_format = I2S_COMM_FORMAT_STAND_I2S;
    c.dma_buf_count = 4;
    c.dma_buf_len = 256;
    c.tx_desc_auto_clear = true;
    c.mclk_multiple = I2S_MCLK_MULTIPLE_256;
    i2s_pin_config_t p = {};
    p.mck_io_num = 4; p.bck_io_num = 5; p.ws_io_num = 7; p.data_out_num = 8;
    p.data_in_num = I2S_PIN_NO_CHANGE;
    if (i2s_driver_install(I2S_NUM_0, &c, 0, nullptr) != ESP_OK || i2s_set_pin(I2S_NUM_0, &p) != ESP_OK) return false;
    /* El códec se configura con su reloj ya en marcha */
    codec = es8311_create(I2C_NUM_0, ES8311_ADDRESS_0);
    es8311_clock_config_t r = {};
    r.mclk_from_mclk_pin = true;
    r.mclk_frequency = FS * 256;
    r.sample_frequency = FS;
    if (!codec || es8311_init(codec, &r, ES8311_RESOLUTION_16, ES8311_RESOLUTION_16) != ESP_OK) return false;
    return xTaskCreate(pitar, "pitar", 4096, nullptr, 2, &tarea) == pdPASS;
}

void sonido_volumen(int v)
{
    static const int NIVEL[4] = {0, 50, 65, 78};
    volumen = v;
    if (codec) es8311_voice_volume_set(codec, NIVEL[v], nullptr);
}

void sonido_avisar(bool fuerte)
{
    if (tarea && volumen) xTaskNotify(tarea, fuerte ? 3 : 1, eSetValueWithOverwrite);
}
