# Fresnel Guard

**The Invisible Wi-Fi Tripwire**

**English** · [Español](README.es.md)

An invisible tripwire made with **two ESP32 boards and nothing else**: no laser, no camera, no motion sensor. One ESP32 sends 100 Wi-Fi packets per second and a Freenove board with a screen watches the line between them. When someone crosses, their body casts a shadow, the signal drops and the screen turns red.

![Fresnel Guard: a hand crosses between the two boards and the screen turns red](docs/img/fresnel-guard.jpg)

▶ **[Watch the video](https://youtu.be/7DToYqrkJKM)** (5:34)

![Line clear, movement nearby and crossing](docs/img/barrera.svg)

**Why does it work?** [The physics, in plain words](PHYSICS.md).

> **Status: works on both real boards, with the transmitter on a power bank.** It also works with a closed wooden door in between. The second line has only been tested with a simulated signal.

## What you need

| | Basic | With direction (optional) |
|---|---|---|
| Receiver | Freenove FNK0104, "2.8 Inch IPS Touch" version, or Freenove CYD FNK0114F (sound not tested yet) | Same |
| Transmitters | **1** classic ESP32, S3 or C3 | **2** |
| What it tells you | Someone crosses | Someone is coming or leaving |
| Power | USB on each board (charger or power bank) | Same |

It does not use your router, join any network or read your data. It is a notice, **not a security alarm**. Use it in your own home and tell the people you live with.

## Install

**From the browser:** install page in [`docs/install`](docs/install/index.html) (Chrome or Edge on a computer).

**With PlatformIO:**

    pio run -e receptor -t upload        Freenove FNK0104
    pio run -e receptor_cyd_freenove -t upload    Freenove CYD FNK0114F
    pio run -e receptor_cyd -t upload    CYD ESP32-2432S028 (not tested on a real board yet)
    pio run -e emisor_esp32 -t upload    classic ESP32
    pio run -e emisor_s3 -t upload       ESP32-S3
    pio run -e emisor_c3 -t upload       ESP32-C3

With two boards plugged in at once, add `--upload-port COMx`.

## 3D-printed cases

PETG, 0.4 mm nozzle, no glue. Each part comes as 3MF (to print) and STEP (to edit).

| Case | Files | Screws |
|---|---|---|
| Freenove FNK0104: front, back cover and 15° stand | [`carcasa/freenove`](carcasa/freenove) | 4 × M3 × 5 mm (board) and 4 × M3 × 8 mm (cover) |
| Transmitter: snap-fit sleeve and bottom cover, for a 30-pin ESP32 with USB-C | [`carcasa/emisor_clip`](carcasa/emisor_clip) | None |

> The cases are printed and tested. They are also on [MakerWorld](https://makerworld.com/en/models/3921583), with a ready-to-print profile. ESP32 boards vary: measure yours before printing the sleeve (it is made for 28.3 × 51.5 mm). The sleeve needs support **only inside its four side slots**: the 3MF has them marked for Bambu Studio (*normal (manual)*, *snug* style). Check them in the preview, and pull them out through the taller part of each slot before fitting the board. The cover needs no supports.

## Place it and try it

1. Put the boards 2 metres or more apart, at waist height and with nothing moving around them. The signal at the top right should read between -45 and -70 dBm.
2. Tap **Calibrate** and leave the line clear until it says **CLEAR** (about 15 s, up to 45 s if something moves).
3. Try nobody, walking nearby, crossing the line and opening the door.

It recalibrates by itself when the transmitter restarts, when a board is moved closer (3 s) or much farther away (20 s). After a small change, tap **Calibrate**.

## Screens

- **Main:** state and a 30 s graph. Calibrate, Pause, Log and Settings.
- **Stealth** (top left): turns off the transmitter's blue light, the sound and the colour light, and dims the screen to the minimum. Crossings are still logged.
- **Log:** the last 60 crossings, with how long ago, duration and drop. It is lost when the board is switched off.
- **Settings:** language (English by default, or Spanish), sound, sensitivity, brightness and colour light.
- **Transmitter:** its blue light, power saving, signal power and "Sleep when paused", by radio. That last one is off by default: many power banks switch off when the transmitter sleeps, and then have to be turned on by hand.

The transmitter's red power LED cannot be turned off by software: cover it.

## Two lines: coming or leaving

Load another ESP32 with `emisor2_esp32`, `emisor2_s3` or `emisor2_c3` and place it farther away. The Freenove uses it as soon as it hears it. Far line first, then the near one: **coming**. The other way round: **leaving**.

## Tests

`pio run -e pc` builds the tests with a simulated signal: 0 false crossings in 40 simulated minutes and 37 of 40 crossings detected when the body takes 10 dB or more. These are simulations: at home it depends on distance and reflections.

The source code comments are in Spanish.

## Support the project

It is free. If you find it useful, you can [☕ buy me a coffee](https://buymeacoffee.com/adriancubas).

More projects on my YouTube channel: [@AdrianCubas1980](https://www.youtube.com/@AdrianCubas1980).

## Licenses

- **Code:** GPL-3.0, see [`LICENSE`](LICENSE).
- **Content** (texts, drawings, photos and case): CC BY-NC-SA 4.0, see [`LICENSE-CONTENIDO.md`](LICENSE-CONTENIDO.md).

Display library: [LovyanGFX](https://github.com/lovyan03/LovyanGFX). Installer: [ESP Web Tools](https://esphome.github.io/esp-web-tools/). ES8311 driver: Espressif.
