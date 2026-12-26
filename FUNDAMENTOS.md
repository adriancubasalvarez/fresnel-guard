# Por qué funciona Fresnel Guard: la física de la barrera invisible

[English](PHYSICS.md) · **Español**

**En una frase:** el emisor es una linterna de una luz que no vemos, la Freenove es un ojo que la mira, y tu cuerpo, que es casi todo agua, hace sombra.

![Línea libre, movimiento cerca y cruce](docs/img/barrera.svg)

## 1. El WiFi es luz que no vemos

La luz, el WiFi y la radio son lo mismo: ondas electromagnéticas. Solo cambia el tamaño de la onda. La del canal 1 (2,412 GHz) mide **12,4 cm**; la de la luz verde, unas 200.000 veces menos.

De ese tamaño sale todo lo demás. Una onda de 12 cm:

- **atraviesa** en buena parte la madera, el pladur y el plástico;
- **rodea** los objetos pequeños;
- **se frena** en el agua y **rebota** en el metal.

## 2. Tu cuerpo hace sombra

El músculo, por su agua y sus sales, absorbe estas ondas: el campo cae a un tercio (37 %) cada **2,2 cm**. Son casi 4 dB por centímetro, así que por dentro del cuerpo no pasa prácticamente nada.

Entonces, ¿por qué la señal no cae a cero cuando cruzas? Porque la onda **te rodea** por los lados. Se llama difracción, y es lo mismo que te deja oír a alguien que está detrás de una esquina.

## 3. La línea no es una línea: es un balón de rugby

La señal no viaja por un hilo, sino por un volumen alargado, la **primera zona de Fresnel**. De ahí viene el nombre del proyecto (se dice «frenél»). Se estrecha en las antenas y es más ancha en el centro:

| Distancia entre placas | Ancho en el centro |
|---|---|
| 2 m | 50 cm |
| 4 m | 70 cm |
| 6 m | 86 cm |

Fórmula: ancho en el centro = √(longitud de onda × distancia).

Para notar algo hay que tapar buena parte de ese volumen. Este es el cálculo ideal, sin paredes ni rebotes, con alguien justo en el centro:

| Distancia | Una mano (8 cm) | Un cuerpo (40 cm) |
|---|---|---|
| 2 m | 2,0 dB | **8,7 dB** |
| 4 m | 1,4 dB | **6,5 dB** |
| 6 m | 1,1 dB | **5,4 dB** |

El aviso salta a partir de 4 dB: **a unos metros, un cuerpo lo dispara y una mano no**. Con las placas casi pegadas, en cambio, la mano tapa casi todo el volumen y también salta.

## 4. Qué son esos dB

Los decibelios cuentan multiplicaciones: **−3 dB es la mitad, −10 dB es la décima parte**.

| Caída | Potencia que sigue llegando |
|---|---|
| 4 dB (el aviso) | 40 % |
| 7 dB | 20 % |
| 14 dB | 4 % |

En nuestras pruebas, los cruces cayeron sobre todo entre **5 y 14 dB**. En estudios de otros autores, un cuerpo quita entre [9 y 18 dB](https://ar5iv.labs.arxiv.org/html/1509.08071) en un patinete y hasta [20 dB](https://www.ncbi.nlm.nih.gov/pmc/articles/PMC6211019/) en una casa.

La señal que llega ya es minúscula. El emisor manda unos 89 milivatios y a la Freenove le llegaban −58 dBm, o sea **1,6 nanovatios**: 56 millones de veces menos. Aun así lo mide 100 veces por segundo.

## 5. Moverse cerca no es cruzar: 51 notas a la vez

En una casa la señal llega por muchos caminos: directa y rebotada en paredes, muebles y personas. Los caminos se suman: unos se refuerzan y otros se anulan, como las olas en una piscina.

El WiFi reparte cada paquete en muchas frecuencias muy juntas. El ESP32 dice con qué fuerza llega cada una: es la **CSI**, información del estado del canal. Usamos 51. Es como oír un acorde en lugar de una nota:

- **Nadie se mueve:** el acorde suena siempre igual.
- **Alguien se mueve cerca:** cambian los rebotes y el acorde tiembla. → *Movimiento cerca*
- **Alguien cruza:** todo el acorde baja de volumen. → *Alguien cruza*

El programa mira las dos cosas: el **temblor** (CSI) y el **volumen** (RSSI).

## 6. Calibrar es aprender el silencio

Durante 10 segundos mide cómo es la señal sin nadie. Paredes, muebles y puerta quedan dentro de esa referencia, y desde entonces solo importa **lo que cambia**. Por eso hay que recalibrar si se mueve una placa.

## 7. Con dos líneas se sabe la dirección

Si se corta primero la línea lejana y luego la cercana, alguien viene. Al revés, se va. No hace falta más física: basta el orden.

## Lo que NO hace

- **No ve siluetas ni sabe quién es.** Solo nota que algo cambia la señal.
- **No distingue** a una persona de un perro grande o de una puerta que se abre.
- **No lee tus datos.** Las placas no se conectan a tu red: solo se envían un número de cuenta y unos ajustes.
- **No es una alarma de seguridad.** Se puede esquivar pasando por fuera, y otra radio puede molestarla.

## ¿Es peligroso?

Emite como cualquier aparato WiFi: menos de 0,1 vatios. Un microondas usa casi la misma frecuencia, pero con unos 800 vatios encerrados en una caja: unas 9.000 veces más. Estas ondas no tienen energía para romper moléculas; a mucha potencia calientan, y aquí no hay potencia para eso.

## Para saber más

- La detección con WiFi ya es un estándar: [IEEE 802.11bf](https://standards.ieee.org/ieee/12207/10365/), publicado en septiembre de 2025.
- [esp-csi](https://github.com/espressif/esp-csi), los ejemplos de Espressif para leer la CSI.
- [Propiedades eléctricas de los tejidos](https://niremf.ifac.cnr.it/docs/DIELECTRIC/home.html), los datos de Gabriel.
