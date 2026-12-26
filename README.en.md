# ABBER Remote · M5StickC Plus2
[Русский](README.md)

Standalone remote for an **ABBER Bequem AC1117S**, built with an M5StickC Plus2 and a 433.92 MHz CC1101. Both sketches use the same wiring and run without Wi-Fi or a phone. Screen labels are in Russian.

| Version | Best for | Screens | Actions |
|---|---|---:|---:|
| [Lite](AbberLite/AbberLite.ino) | Everyday use with three physical buttons | 4 | 8 |
| [Full](AbberRemote.ino) | Backup remote with full flush, heat controls, lid and profiles | 10 | 19 |

[Commands and encoding](PROTOCOL.md) · [Machine-readable CSV](commands.csv) · [Wiring diagram](wiring.png)

## Lite · three-button controls

The owner tested Lite on the original unit and prefers it for daily use. Four screens cover the most frequent actions. You can stop from any screen.

![Lite screen preview showing wash, drying, pressure and nozzle controls](AbberLite.png)

Tap the **front button A** to cycle through screens. **Hold A for 650 ms to stop** from any page. Tap a side button to send its command on release. The triangles indicate the matching side button.

| Screen | Upper B · left icon | Lower C · right icon |
|---|---|---|
| 1. Hygiene | Small flush | Rear wash |
| 2. Drying | Dry | Stop |
| 3. Pressure | Increase | Decrease |
| 4. Nozzle | Closer | Farther |

The display dims after 30 seconds. The next tap still performs its action. The lower C button doubles as the power key. Holding either side button for 1.1 seconds or longer cancels its action.

## Install or switch versions

1. Extract the GitHub ZIP. For **Lite**, open [AbberLite/AbberLite.ino](AbberLite/AbberLite.ino) in Arduino IDE. For **Full**, rename the extracted root folder to `AbberRemote` and open [AbberRemote.ino](AbberRemote.ino) in that folder.
2. Select M5StickCPlus2 and the USB port. Both builds use M5Stack 3.3.10, M5GFX 0.3.2 and SmartRC-CC1101-Driver-Lib 3.0.2.
3. Upload the selected sketch. The device runs one version at a time. Upload the other sketch to switch versions without rewiring.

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

## Full version · two-button controls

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

## Testing and limitations

Both flush commands were tested with v0.1. The full set of 19 actions has not been individually verified on hardware. Frames came from one remote and other units may use different codes.

Keep the factory remote handy and verify STOP with drying first. The serial monitor at 115200 reports local transmission only. Each action sends four copies of a 56-bit capture. Frames can carry other settings. Temperature buttons cycle through recorded samples, with no inferred degrees. Pressure and nozzle use one frame per direction and may recall a fixed setting. The profile, lid and seat assignments are inferred from capture order. The battery gauge is approximate.

[CC1101 · Texas Instruments](https://www.ti.com/product/CC1101) · [M5StickC Plus2](https://docs.m5stack.com/en/core/StickC-Plus2) · [SmartRC](https://github.com/LSatan/SmartRC-CC1101-Driver-Lib)
