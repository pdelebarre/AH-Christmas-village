# AH Christmas village

Transforming the Albert Heijn Christmas village into a sound and light show.

All 20 objects light up one by one, each with its own light effect and sound, followed by an orchestral finale. One push button changes the mode. A web page on your phone changes the lamps, sounds and order, without a computer.

![Finished solder board in 3D](docs/3d/images/solder-board-top.png)

## Start here

| I want to… | Go to |
|---|---|
| Build it, step by step | [Build instructions](docs/build-instructions.md) |
| See the wiring in 3D | [3D models](docs/3d/README.md) |
| Load the program | [`firmware/village`](firmware/village) and [step 2](docs/build-instructions.md#2-load-the-program) |
| Find a fault | [Troubleshooting](docs/build-instructions.md#8-troubleshooting) |

## How it works

| Part | Job |
|---|---|
| Wemos D1 mini (ESP8266) | Runs the show, decodes the MP3 files, serves the setup page |
| Adafruit TLC5947 | Drives the lamps: 24 outputs, 20 used, about 15 mA each, no resistors |
| MAX98357A | I2S amplifier for the small speaker (8 Ω, 1 W) |
| microSD module, 3.3 V type | Holds the sounds and settings |
| Push button | Short press: next mode. Hold 2 seconds: setup Wi-Fi |

The original Albert Heijn string lamps stay in use. Everything fits under the village: the height limit is 20 mm.

## Button

| Mode | Flashes | What happens |
|---|---|---|
| Off | none | Dark and silent |
| Fixed lights | 1 | All lamps on |
| Light show | 2 | Lamps one by one with effects, no sound |
| Light + sound | 3 | Each object with its own sound, then a finale |
| Concert | 4 | All lamps on: a medley, then all carols. Press twice quickly for the next one |

## Status on 31 December 2026

- Working on the real hardware: D1 mini, button, card, lamp driver, amplifier and speaker. All 20 lamps are soldered and tested.
- **Not yet confirmed on the real board:** the program version of 30 December (concert mode, lights per carol, more stable setup Wi-Fi).
- Assumed, not confirmed: lamp 1 to 20 follow the order of the standard object list.

## Not in this repository

- The sound files. The program needs them on the microSD card: `village-sdcard-v2.zip` (effects and orchestra) and `village-concert.zip` (carols and the medley). See [the card layout](docs/build-instructions.md#3-prepare-the-microsd-card).
- `village_test.ino`, the small test program that the solder board guide uses.
