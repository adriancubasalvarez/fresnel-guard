# Fresnel Guard

**La barrera invisible WiFi**

[English](README.md) · **Español**

Una barrera invisible hecha con **dos ESP32 y nada más**: sin láser, sin cámara y sin sensor de movimiento. Un ESP32 emite 100 paquetes WiFi por segundo y una Freenove con pantalla vigila la línea entre los dos. Si alguien la cruza, su cuerpo hace sombra, la señal cae y la pantalla se pone roja.

![Fresnel Guard: una mano cruza entre las dos placas y la pantalla se pone roja](docs/img/fresnel-guard.jpg)

▶ **[Ver el vídeo](https://youtu.be/7DToYqrkJKM)** (5:34, en inglés)

![Línea libre, movimiento cerca y cruce](docs/img/barrera.svg)

**¿Por qué funciona?** [La física, explicada sin fórmulas raras](FUNDAMENTOS.md).

> **Estado: funciona con las dos placas reales y el emisor en una powerbank.** También funciona con una puerta de madera cerrada en medio. La segunda línea solo está probada con señal simulada.

## Qué necesitas

| | Básica | Con dirección (opcional) |
|---|---|---|
| Receptor | Freenove FNK0104, versión «2.8 Inch IPS Touch», o la CYD de Freenove FNK0114F (sonido sin probar) | La misma |
| Emisores | **1** ESP32 normal, S3 o C3 | **2** |
| Qué dice | Alguien cruza | Alguien viene o se va |
| Alimentación | USB en cada placa (cargador o powerbank) | Igual |

No usa el router, no se conecta a ninguna red y no lee tus datos. Es un aviso, **no una alarma de seguridad**. Úsala en tu casa y avisa a quien viva contigo.

## Instalar

**Desde el navegador:** página de instalación en [`docs/instalar`](docs/instalar/index.html) (Chrome o Edge en un ordenador).

**Con PlatformIO**, según la placa:

    pio run -e receptor -t upload        Freenove FNK0104
    pio run -e receptor_cyd_freenove -t upload    CYD Freenove FNK0114F
    pio run -e receptor_cyd -t upload    CYD ESP32-2432S028 (sin probar en una placa real)
    pio run -e emisor_esp32 -t upload    ESP32 normal
    pio run -e emisor_s3 -t upload       ESP32-S3
    pio run -e emisor_c3 -t upload       ESP32-C3

Con dos placas conectadas a la vez, añade `--upload-port COMx`.

## Carcasas impresas en 3D

PETG, boquilla de 0,4 mm, sin pegamento. Cada pieza viene en 3MF (para imprimir) y en STEP (para editar).

| Carcasa | Archivos | Tornillos |
|---|---|---|
| Freenove FNK0104: frontal, tapa trasera y soporte a 15° | [`carcasa/freenove`](carcasa/freenove) | 4 × M3 × 5 mm (placa) y 4 × M3 × 8 mm (tapa) |
| Emisor: funda a presión y tapa inferior, para un ESP32 de 30 pines con USB-C | [`carcasa/emisor_clip`](carcasa/emisor_clip) | Ninguno |

> Las carcasas están impresas y probadas. También están en [MakerWorld](https://makerworld.com/en/models/3921583), con el perfil listo para imprimir. Las placas ESP32 varían: mide la tuya antes de imprimir la funda (está hecha para 28,3 × 51,5 mm). La funda lleva soporte **solo dentro de sus cuatro ranuras laterales**: el 3MF las trae marcadas para Bambu Studio (*normal (manual)*, estilo *ajustado*). Compruébalo en la vista previa y sácalo por el tramo alto de cada ranura antes de meter la placa. La tapa no necesita soportes.

## Colocar y probar

1. Emisor en el pasillo, frente a la puerta y a la altura de la cintura. Freenove dentro, junto a la puerta y quieta.
2. Enciende los dos, pulsa «Calibrar» y deja la línea libre 15 s.
3. Prueba: nadie; andar cerca sin cruzar; cruzar la línea; abrir la puerta.

Se calibra sola si se apaga y enciende el emisor, si se acerca una placa (3 s) o si se aleja mucho (20 s). Si la puerta queda en otra posición o el cambio es pequeño, pulsa «Calibrar».

## Pantallas

- **Principal:** estado y gráfica de 30 s. Botones: Calibrar, Pausar (no avisa ni apunta), Registro y Ajustes.
- **Registro:** los últimos 60 cruces, con hace cuánto, duración y caída. «Borrar todo» pide un segundo toque y pone el contador a cero. Se pierde al apagar la placa.
- **Ajustes** (se guardan): idioma (arranca en inglés; para español, **Settings → Language**), sonido, sensibilidad, brillo (pantalla y luz) y luz de color.
- **Emisor** (desde Ajustes): su luz azul, ahorro de energía y potencia, por radio. Dice si el emisor lo ha confirmado.

## Sigilo

Botón arriba a la izquierda de la pantalla principal. Apaga la luz azul del emisor, el sonido y la luz de color, y baja la pantalla al mínimo. Los cruces se siguen apuntando. Al quitarlo vuelven los ajustes de antes. Se recuerda aunque se apague la placa. El LED rojo de alimentación del emisor no se puede apagar por programa: hay que taparlo.

## Luz de color de la Freenove

«Solo avisos»: tres destellos rojos y rojo fijo si cruzan, azul si se va, azul respirando al calibrar y ámbar respirando si se pierde el emisor. «Siempre» añade verde tenue si está libre y ámbar si hay movimiento cerca. En pausa, apagada.

## Ahorro y reposo del emisor

- **Ahorro:** 40 paquetes por segundo en vez de 100. La radio sigue encendida, así que el ahorro es moderado.
- **Dormir en pausa** (de fábrica, No): si lo activas, al pausar la barrera el emisor apaga la radio y duerme, despertando un instante cada segundo. Al activar vuelve en 1 o 2 s. Muchas powerbanks se apagan con tan poco consumo y entonces hay que encenderlas a mano: úsalo solo con cargador o con una powerbank de baja corriente.
- El LED rojo de alimentación de muchas placas no se puede apagar por programa.
- El emisor no hace ningún sonido.

## Segunda línea: saber si viene o se va

Carga otro ESP32 como segundo emisor y ponlo más lejos de la puerta. La Freenove lo usa sola al oírlo:

    pio run -e emisor2_esp32 -t upload   (o emisor2_s3, emisor2_c3)

- Lejos y luego cerca: VIENE, tres pitidos. Cerca y luego lejos: SE VA. Solo lejos: se apunta sin avisar.
- Solo probado con señal simulada.

## Por USB

    pio device monitor -e receptor --filter log2file

Columnas: ms, caída en dB, umbral en dB, nivel de movimiento, paquetes/s, medidas/s, RSSI, estado (0 calibrando, 1 sin señal, 2 libre, 3 cerca, 4 cortada), cruces, estado de la segunda línea y enlace (0 no se oye el emisor, 1 emisor antiguo, 2 enviando orden, 3 confirmada).

Teclas: `c` calibrar, `p` pausa, `s` sigilo, `e` luz del emisor, `a` ahorro, `w` potencia, `d` dormir en pausa, `i` idioma, `l` ver el registro, `b` borrarlo, `t` probar el LED de color, `?` ayuda.

## Archivos

- `include/barrera.h`: decide si se ha cortado la línea; `include/detector.h`: movimiento.
- `include/vigilante.h`: registro, pausa y dirección con dos líneas.
- `include/luz.h`: colores del LED.
- `include/enlace.h`: canal WiFi, paquetes y órdenes al emisor.
- `src/emisor/`, `src/receptor/`: los dos programas. Lo propio de cada pantalla está en `freenove.cpp` y `cyd/`.
- `pruebas/prueba_pc.cpp`: pruebas con señal simulada (`pio run -e pc`).

## Pruebas

`pio run -e pc` compila las pruebas con señal simulada: 0 cruces falsos en 40 minutos simulados y 37 de 40 cruces detectados cuando el cuerpo quita 10 dB o más. Son simulaciones: en casa depende de la distancia y de los rebotes.

## Apoya el proyecto

Es gratis. Si te sirve, puedes [☕ invitarme a un café](https://buymeacoffee.com/adriancubas).

Más proyectos en mi canal de YouTube: [@AdrianCubas1980](https://www.youtube.com/@AdrianCubas1980).

## Licencias

- **Código:** GPL-3.0, ver [`LICENSE`](LICENSE).
- **Contenido** (textos, dibujos, fotos y carcasa): CC BY-NC-SA 4.0, ver [`LICENSE-CONTENIDO.md`](LICENSE-CONTENIDO.md).

Librería de pantalla: [LovyanGFX](https://github.com/lovyan03/LovyanGFX). Instalador: [ESP Web Tools](https://esphome.github.io/esp-web-tools/). Control del ES8311: Espressif.
