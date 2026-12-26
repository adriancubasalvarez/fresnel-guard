/** Lo que comparten emisor y receptor. */
#pragma once
#include <stdint.h>

#define CANAL_WIFI 1            // elige uno alejado del de tu router
#define MS_NORMAL 10            // 100 paquetes por segundo
#define MS_AHORRO 25            // 40 por segundo
#define MS_REPOSO 1000          // un saludo por segundo, durmiendo entre medias
#define MARCA_BARRERA 0x52524142u
#define MARCA_ORDEN 0x4E44524Fu

/* Cómo debe estar el emisor. La Freenove manda la que quiere y el emisor
 * repite en cada paquete la que tiene: así se sabe si ha llegado. */
struct __attribute__((packed)) Config {
    uint8_t led, ahorro, potencia /* 0..2 */, reposo;
    bool operator==(const Config &o) const { return led == o.led && ahorro == o.ahorro && potencia == o.potencia && reposo == o.reposo; }
};
struct __attribute__((packed)) PaqueteBarrera {
    uint32_t marca;
    uint8_t emisor;             // 1 = junto a la puerta; 2 = segunda línea
    uint32_t numero;
    Config config;
};
/* La primera versión del emisor no mandaba la configuración */
#define LARGO_ANTIGUO (sizeof(PaqueteBarrera) - sizeof(Config))

struct __attribute__((packed)) Orden {
    uint32_t marca;
    Config config;
};
