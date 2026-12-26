# ABBER Remote · M5StickC Plus2
[Русский](README.md)

**19 commands · 10 screens · 433.92 MHz**

[Commands and encoding](PROTOCOL.md) · [Machine-readable CSV](commands.csv) · [Arduino sketch](AbberRemote.ino)

Standalone 433.92 MHz remote for one ABBER Bequem AC1117S unit. Only the two flush commands were tested on the appliance with the original version. Other units may use different codes.

If using GitHub’s ZIP, rename the extracted directory to `AbberRemote` to match the sketch. Open `AbberRemote.ino` in Arduino IDE. Select M5StickCPlus2 and the USB port. Built with M5Stack 3.3.10, M5GFX 0.3.2 and SmartRC-CC1101-Driver-Lib 3.0.2.

## Hardware and wiring

Use an M5StickC Plus2 and the blue CC1101 module marked 433M with an SMA connector, 433 MHz antenna and 2×4 header. G32 and G33 are on the bottom Grove port. Power the board from the top 3V3 pin. Leave the red 5 V Grove lead disconnected. Power off before wiring. Colors refer to the diagram.

![M5StickC Plus2 and blue CC1101 module wiring](wiring.png)

| Pin | CC1101 | M5StickC Plus2 | Diagram color |
|---|---|---|---|
| 1 | GND | GND | Black |
| 2 | VCC | 3V3 | Red |
| 3 | GDO0 | G25 | Green |
| 4 | CSN | G26 | Blue |
| 5 | SCK | G0 | Orange |
| 6 | MOSI | G32 | Purple |
| 7 | MISO | G33 | Pink |
| 8 | GDO2 | NC | — |

## Controls

Tap A or B to send the corresponding on-screen action. Hold B for 550 ms to advance. Press both together and release to return to flush. Hold A for 650 ms for STOP. The first tap wakes the display after 30 seconds of inactivity. Screen labels are in Russian.

| Page | A | B |
|---|---|---|
| 1 | Full flush | Small flush |
| 2 | Lid | Seat |
| 3 | Rear wash | Front wash |
| 4 | Child mode | STOP |
| 5 | Dry | Light / massage |
| 6 | Seat heat | Water heat |
| 7 | Air heat | STOP |
| 8 | Pressure up | Pressure down |
| 9 | Nozzle closer | Nozzle farther |
| 10 | Profile 1 | Profile 2 |

Keep the factory remote handy and verify STOP with drying first. The serial monitor at 115200 reports local transmission only. Each action sends four copies of a 56-bit capture. Frames can carry other settings. Temperature buttons cycle through recorded samples, with no inferred degrees. Pressure and nozzle use one frame per direction and may recall a fixed setting. The profile, lid and seat assignments are inferred from capture order. The battery gauge is approximate.

[CC1101 · Texas Instruments](https://www.ti.com/product/CC1101) · [M5StickC Plus2](https://docs.m5stack.com/en/core/StickC-Plus2) · [SmartRC](https://github.com/LSatan/SmartRC-CC1101-Driver-Lib)
