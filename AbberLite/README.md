# ABBER Lite
[Русский](../README.md) · [English](../README.en.md) · [AbberLite.ino](AbberLite.ino)

Пульт на каждый день. Верхняя боковая кнопка B выбирает левую иконку, нижняя C — правую. Нажмите центральную A для смены экрана или удерживайте её 0,65 с для остановки. Для полной версии откройте [AbberRemote.ino](../AbberRemote.ino).

Everyday remote. Tap the upper side button B for the left icon or the lower C for the right. Tap the front button A to change screens or hold it for 650 ms to stop. For the full version, open [AbberRemote.ino](../AbberRemote.ino).

![ABBER Lite](../AbberLite.png)

## Подключение CC1101 · Wiring

**В этой папке находится Lite 1.0.** Для [AbberLite.ino](AbberLite.ino) нужны семь проводов, включая G32 и G33 на нижнем порту Grove. Для подключения только через верхнюю гребёнку HAT выберите [Lite 2.0](../AbberLite2/). Ей нужны пять проводов.

**This folder contains Lite 1.0.** The sketch uses seven wires, including G32 and G33 on the bottom Grove port. For a five-wire setup using only the top HAT connector, use [Lite 2.0](../AbberLite2/).

| № | CC1101 433M V2.0 | Lite 1.0 · AbberLite | Lite 2.0 · AbberLite2 |
|---|---|---|---|
| 1 | GND | GND | GND |
| 2 | VCC | 3V3 | 3V3 |
| 3 | GDO0 | **G25** | NC |
| 4 | CSN | G26 | G26 |
| 5 | SCK | G0 | G0 |
| 6 | MOSI | G32 · Grove | **G25** |
| 7 | MISO | G33 · Grove | NC |
| 8 | GDO2 | NC | NC |

**NC** — оставить свободным / leave disconnected.

Перед подключением выключите стик и отсоедините USB. Питайте модуль от **3V3**. Красный провод Grove (5 В) оставьте свободным. Подключите антенну 433 МГц до первой передачи.

Power off the Stick and unplug USB before wiring. Use **3V3** for VCC. Leave the red Grove wire (5 V) disconnected. Attach the 433 MHz antenna before transmitting.

### Схема только для Lite 1.0 · Lite 1.0 wiring only

![M5StickC Plus2 + CC1101 · Lite 1.0](../wiring.png)
