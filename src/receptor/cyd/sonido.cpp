/** Pitidos por el altavoz de la CYD: el DAC del GPIO26 genera el tono solo. */
#include "../sonido.h"
#include <Arduino.h>
#include <driver/dac.h>

static TaskHandle_t tarea = nullptr;
static int volumen = 2;

static void amplificador(bool si)
{
#ifdef PIN_AMPLIFICADOR                 // activo a nivel bajo
    digitalWrite(PIN_AMPLIFICADOR, si ? LOW : HIGH);
#endif
}

static void tono(uint32_t hz, int ms)
{
    static const dac_cw_scale_t NIVEL[4] = {DAC_CW_SCALE_8, DAC_CW_SCALE_8, DAC_CW_SCALE_4, DAC_CW_SCALE_2};
    dac_cw_config_t c = {};
    c.en_ch = DAC_CHANNEL_2;
    c.scale = NIVEL[volumen];
    c.phase = DAC_CW_PHASE_0;
    c.freq = hz;
    dac_cw_generator_config(&c);
    dac_cw_generator_enable();
    dac_output_enable(DAC_CHANNEL_2);
    vTaskDelay(pdMS_TO_TICKS(ms));
    dac_cw_generator_disable();
    dac_output_disable(DAC_CHANNEL_2);
}

static void pitar(void *)
{
    while (true) {
        uint32_t veces = 0;
        xTaskNotifyWait(0, UINT32_MAX, &veces, portMAX_DELAY);
        amplificador(true);
        vTaskDelay(pdMS_TO_TICKS(20));
        for (int i = 0; i < (int)veces; i++) {
            tono(veces > 1 ? 1800 : 900, 90);
            vTaskDelay(pdMS_TO_TICKS(60));
        }
        amplificador(false);
    }
}

bool sonido_iniciar()
{
#ifdef PIN_AMPLIFICADOR
    pinMode(PIN_AMPLIFICADOR, OUTPUT);
#endif
    amplificador(false);
    return xTaskCreate(pitar, "pitar", 3072, nullptr, 2, &tarea) == pdPASS;
}

void sonido_volumen(int v) { volumen = v; }

void sonido_avisar(bool fuerte)
{
    if (tarea && volumen) xTaskNotify(tarea, fuerte ? 3 : 1, eSetValueWithOverwrite);
}
