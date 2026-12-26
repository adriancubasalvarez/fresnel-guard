# Why Fresnel Guard works: the physics of the invisible tripwire

**English** · [Español](FUNDAMENTOS.md)

**In one sentence:** the transmitter is a torch shining a light we cannot see, the Freenove is an eye watching it, and your body, mostly water, casts a shadow.

![Line clear, movement nearby and crossing](docs/img/barrera.svg)

## 1. Wi-Fi is light we cannot see

Light, Wi-Fi and radio are the same thing: electromagnetic waves. Only the size changes. On channel 1 (2.412 GHz) the wave is **12.4 cm** long; green light is about 200,000 times shorter. A 12 cm wave largely **goes through** wood, plasterboard and plastic, **bends around** small objects, is **absorbed** by water and **bounces** off metal.

## 2. Your body casts a shadow

Muscle, with its water and salts, absorbs these waves: the field drops to 37% every **2.2 cm**, almost 4 dB per centimetre. Practically nothing goes through you. The signal does not fall to zero because the wave **bends around** you. That is diffraction, the same effect that lets you hear someone around a corner.

## 3. The line is really a rugby ball

The signal travels through a long volume, the **first Fresnel zone** (say "fray-NEL"; it gives the project its name), narrow at the antennas and widest in the middle: √(wavelength × distance).

| Distance | Width in the middle | Hand (8 cm) blocks | Body (40 cm) blocks |
|---|---|---|---|
| 2 m | 50 cm | 2.0 dB | **8.7 dB** |
| 4 m | 70 cm | 1.4 dB | **6.5 dB** |
| 6 m | 86 cm | 1.1 dB | **5.4 dB** |

That is the ideal calculation, with no walls or reflections and someone exactly in the middle. The alert starts at 4 dB, so **a few metres apart a body triggers it and a hand does not**. With the boards almost touching, a hand covers most of the volume and triggers it too.

## 4. What those dB mean

Decibels count multiplications: **−3 dB is half, −10 dB is a tenth**. At the 4 dB alert, 40% of the power still arrives; at 7 dB, 20%; at 14 dB, 4%. In our tests most crossings dropped **5 to 14 dB**. Other authors measured [9 to 18 dB](https://ar5iv.labs.arxiv.org/html/1509.08071) on a scooter and up to [20 dB](https://www.ncbi.nlm.nih.gov/pmc/articles/PMC6211019/) in a home.

The transmitter sends about 89 milliwatts and the Freenove was receiving −58 dBm, or **1.6 nanowatts**: 56 million times less, measured 100 times a second.

## 5. Moving nearby is not crossing: 51 notes at once

Indoors the signal arrives directly and bounced off walls, furniture and people, and all those paths add up or cancel out. Wi-Fi spreads every packet over many close frequencies, and the ESP32 reports the strength of each one: the **CSI**, channel state information. We use 51. Think of a chord instead of a note:

- **Nobody moves:** the chord stays the same.
- **Someone moves nearby:** the reflections change and the chord wobbles.
- **Someone crosses:** the whole chord gets quieter.

The program watches both the **wobble** (CSI) and the **volume** (RSSI).

## 6. Calibrating is learning the silence

For 10 seconds it measures the signal with nobody there. Walls, furniture and door become part of the reference; from then on only **changes** matter. Move a board and it has to calibrate again.

## 7. Two lines give the direction

Far line first, then the near one: someone is coming. The other way round: leaving.

## What it does NOT do

- It does not see shapes or know who you are, and cannot tell a person from a large dog or an opening door.
- It does not read your data: the boards never join your network. They only exchange a counter and some settings.
- It is not a security alarm: it can be walked around, and other radios can disturb it.

## Is it dangerous?

It transmits like any Wi-Fi device: less than 0.1 watts. A microwave oven uses almost the same frequency with about 800 watts inside a closed box, some 9,000 times more. These waves cannot break molecules; at high power they heat, and there is no such power here.

## Read more

- Wi-Fi sensing is now a standard: [IEEE 802.11bf](https://standards.ieee.org/ieee/12207/10365/), published in September 2025.
- [esp-csi](https://github.com/espressif/esp-csi), Espressif's CSI examples.
- [Electrical properties of body tissues](https://niremf.ifac.cnr.it/docs/DIELECTRIC/home.html) (Gabriel's data).
