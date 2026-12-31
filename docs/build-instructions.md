# Build instructions

Build and test on a breadboard first. Then move to the solder board. The [3D models](3d/README.md) show every step below from all sides.

1. [Parts and tools](#1-parts-and-tools)
2. [Load the program](#2-load-the-program)
3. [Prepare the microSD card](#3-prepare-the-microsd-card)
4. [Build on the breadboard](#4-build-on-the-breadboard)
5. [Build the solder board](#5-build-the-solder-board)
6. [Connect the 20 lamps](#6-connect-the-20-lamps)
7. [Install and use](#7-install-and-use)
8. [Troubleshooting](#8-troubleshooting)

## Rules that prevent damage

- **The microSD module gets 3.3 V, never 5 V.** The type used here has no regulator.
- **Never swap 3V3 and GND on the microSD module.** Read the names printed on your own module.
- **The 470 µF capacitor has a direction.** The leg next to the stripe goes to –. The wrong way round it can burst.
- **Never connect a speaker wire to GND.** Both come straight from the amplifier.
- **Unplug the USB** before you change a wire or solder.
- **Never connect /OE of the TLC5947 to D3.** That can stop the D1 mini from starting.

## 1. Parts and tools

| Part | Number | Notes |
|---|---|---|
| Wemos D1 mini, USB-C, CH340 | 1 | A spare is useful |
| Adafruit TLC5947 | 1 | 24-channel LED driver |
| MAX98357A | 1 | Pins LRC, BCLK, DIN, GAIN, SD, GND, VIN |
| microSD module, **3.3 V type** | 1 | Pins 3V3, CS, MOSI, CLK, MISO, GND |
| microSD card | 1 | 32 GB or less |
| Speaker 20 × 14 mm, 8 Ω, 1 W | 1 | |
| Capacitor 470 µF, 10 V or more | 1 | |
| Push button, momentary | 1 | A panel button with a nut is best for the final build |
| Breadboard, 830 holes, and jumper wires | 1 | For the test build |
| ElectroCookie-type solder board, 30 rows | 1 | 88.9 × 52.1 mm |
| Female sockets, 2.54 mm | 2 × 8, 1 × 7, 2 × 6 pins | 8.5 mm tall; 5 mm ones save height |
| Solid wire 0.5–0.6 mm, thin flexible wire, heat-shrink | | |
| USB-C charger, 5 V 2 A | 1 | A weaker one can cause restarts |

Tools: soldering iron, thin solder with flux, side cutters, multimeter, masking tape.

## 2. Load the program

1. Install Arduino IDE 2.
2. In Settings, add this boards manager URL: `https://arduino.esp8266.com/stable/package_esp8266com_index.json`
3. In Boards Manager, install **esp8266**. Version 3.1.2 was used here.
4. In Library Manager, install **ESP8266Audio** (Earle F. Philhower) and **Adafruit TLC5947**.
5. Open `firmware/village/village.ino`. Keep `page.h` in the same folder.
6. Choose the board **LOLIN(WEMOS) D1 R2 & mini** and CPU Frequency **160 MHz**.
7. Optional: change `AP_PASS` at the top of the program. The standard password is public in this repository.
8. Take the D1 mini **out of the board**, connect it with a USB data cable and click Upload.

## 3. Prepare the microSD card

Format the card as **FAT32**. Copy these folders to the top of the card:

| On the card | Contents |
|---|---|
| `/sounds/*.mp3` | One effect per object |
| `/orch/01.mp3` … `20.mp3` | Optional music between the objects. Off by default |
| `/orch/finale.mp3` | The medley |
| `/concert/*.mp3`, `/concert/list.txt` | The carols, their order and the timing of their lights |
| `/village/config.txt`, `/village/mode.txt` | Settings. The program makes them itself |

On a Mac, run `dot_clean /Volumes/VILLAGE` before you eject the card (VILLAGE is the name of the card).

Use mono MP3 files, 44.1 kHz, 128 kbps. The program recognises the medley by its exact size (1,388,086 bytes). Any other finale plays with a normal sparkle.

<details>
<summary>File formats</summary>

`config.txt`: a header line, then one line per object in lighting order.

```
V4 <volume 0-30> <seconds of music between objects, 0 = none> <hold seconds> <lights follow sound 0-2>
<output 0-23, 255 = none> <effect 0-4> <brightness 0-100> <sound file or -> <name>
```

Effects: 0 steady, 1 candle, 2 breathe, 3 twinkle, 4 blink.

`list.txt`: one line per carol.

```
<file> <light pattern 0-5> <start ms> <beat µs> <beats per bar> <full orchestra ms> <end ms> <title>
```

MP3 files that are not in the list play after the others.

</details>

## 4. Build on the breadboard

3D model: [`breadboard-guide.html`](3d/breadboard-guide.html)

Place the board with **row a towards you and column 1 on the left**. Top rails: 3.3 V and GND. Bottom rails: 5 V and GND. Always follow the printed + and –.

### Pin map

This is the same for the breadboard and the solder board.

| Module | Pin | D1 mini |
|---|---|---|
| TLC5947 | LAT / DIN / CLK | D0 / D1 / D2 |
| TLC5947 | /OE | No wire, or GND |
| MAX98357A | BCLK / LRC / DIN | D8 / D4 / RX |
| microSD | CLK / MISO / MOSI / CS | D5 / D6 / D7 / TX |
| Button | One side / other side | A0 / 3V3, no resistor |

### Wires

| Part | Position or wire |
|---|---|
| D1 mini | Row b = 3V3 … RST, row i = 5V … TX, columns 2–9, USB-C left, chip side up |
| Power | a2 → Top +; j2 → Bottom +; j3 → Bottom –; Bottom – 12 → Top – 12 |
| Amplifier, pins j14–j20 | f14 → j4; g15 → a3; h16 → j8; f19 → Top – 22; f20 → Bottom + 18 |
| microSD, pins a24–a29 | e24 → c2; e25 → j9; e26 → a4; e27 → a6; e28 → a5; e29 → Bottom – 17 |
| TLC5947 | a7 → LAT; j6 → CLK; j7 → DIN; Bottom – 20 → GND; Bottom + 21 → V+ |
| Button, columns 44 and 46 | j44 → a8; j46 → Top + 46 |
| Capacitor | Long leg Bottom + 35; stripe Bottom – 36 |

Test everything here before you solder: lights, card, sound and button.

## 5. Build the solder board

3D model: [`solder-board-guide.html`](3d/solder-board-guide.html)

![Underside with all solder points](3d/images/solder-board-underside.png)

Place the board with **1 on the left and row A towards you**. Parts go in from the top. Solder on the underside. Every module sits in a socket, so you can take it out again.

### Sockets

| Socket | Holes | Pins from left to right |
|---|---|---|
| D1 mini, front | 1B–8B | 3V3, D8, D7, D6, D5, D0, A0, RST |
| D1 mini, back | 1I–8I | 5V, G, D4, D3, D2, D1, RX, TX |
| microSD | 14E–19E | GND, MISO, CLK, MOSI, CS, 3V3 |
| MAX98357A | 12F–18F | LRC, BCLK, DIN, GAIN, SD, GND, VIN |
| TLC5947 | 22F–27F | LAT, /OE, CLK, DIN, GND, V+ |

### The 19 wires

Solder them in this order and test after each group. J+ and J– are the rails next to row J. A– is the inner rail next to row A.

| Group | Wires | Test |
|---|---|---|
| Power | 1J → J+ 1; 2J → J– 2 | + to –: no lasting beep. The D1 mini starts |
| Card | 14A → A– 14; 1C → 19A; 8H → 18D; 4A → 15A; 5A → 16A; 3A → 17A | 19E to + rail: silent. The card is found |
| Lights | 23J → J– 23; 26J → J– 26; 27J → J+ 27; 5J → 24J; 6J → 25J; 6D → 22H | Lamps go on and off |
| Sound | 17J → J– 17; 18J → J+ 18; 3G → 12G; 7J → 14J; 2D → 13H | Clear beep |

Also:

- **Right edge:** join the two gold rings. This connects the two – rails. Leave the pair on the left edge open.
- **Capacitor:** long leg in J+ 9, stripe in J– 9.
- **Button:** two loose wires, from 1A (3V3) and 7A (A0), to diagonally opposite legs.

### A good joint

Heat the gold ring **and** the wire together for 2 seconds. Then feed solder to the ring. A good joint is a small shiny cone with no bare ring. A ball on the wire only is a bad joint. Bad joints caused most faults in this build. Practise in 30A, 30C and 30E.

## 6. Connect the 20 lamps

Keep the Albert Heijn string. Leave its **+ wire whole** and cut only the **– wire** between the lamps. This gives 21 wires to the TLC5947: one + and twenty –.

On the TLC5947, the **outer** hole of each pair is V+. The **inner** hole, next to the number, is the output (–).

| Lamp | Object | Output | Lamp | Object | Output |
|---|---|---|---|---|---|
| 1 | Kerstboom | 23 | 11 | AH to go koffiekraam | 12 |
| 2 | AH Zaans huisje | 22 | 12 | Stella Artois chalet | 14 |
| 3 | Lurpak bakkerij | 21 | 13 | Dreft B&B | 3 |
| 4 | Allerhande restaurant | 10 | 14 | Dr. Oetker pizzeria | 13 |
| 5 | Elovena molen | 4 | 15 | Koopmans oliebollenkraam | 16 |
| 6 | Reuzenrad | 5 | 16 | Arla boerderij | 17 |
| 7 | Draaimolen | 6 | 17 | Gall & Gall slijterij | 18 |
| 8 | Chocomel kraam | 7 | 18 | M&M bioscoop | 11 |
| 9 | Nescafé koffiebranderij | 8 | 19 | Care spa | 20 |
| 10 | AH Bezorgbus | 9 | 20 | Stoomtrein | 19 |

Outputs 0, 1, 2 and 15 are free. If a lamp and an object do not match, change it on the Mapping tab. No soldering is needed.

## 7. Install and use

### Fit it under the village

- The board is about 17 mm tall, plus 2–3 mm for the solder points. The limit is 20 mm, so **measure yours first**.
- Put a thin plastic sheet under the board, so that no solder point touches metal. Use feet of 3 mm at most, or 2 mm if it is tight.
- The TLC5947 sticks out about 2 cm. Support its end with a piece of foam.
- Do not wrap the board in foam: the amplifier and the D1 mini need air.
- Mount the button in the front edge of the base. Put the speaker face down over a few small holes.

### Setup page

1. Hold the button for 2 seconds. The lamps flash 5 times and then glow softly.
2. Join the Wi-Fi **Winterdorp**, password **kerstdorp**.
3. Open `http://192.168.4.1` in the browser.

| Tab | What you can do |
|---|---|
| Mapping | Lamp, sound, effect and order of each object. Check all lamps and sounds. Beep test |
| Sounds | Add (up to 4 MB), play and delete effects |
| Concert | Add (up to 8 MB), play and delete carols |
| Orchestra | Replace the tracks and the finale |
| Settings | Volume, music between objects, hold time, lights that follow the sound |

Uploads and deletes happen at once. Other changes are saved when you press **Save and close**. The Wi-Fi closes by itself after 15 minutes without use.

## 8. Troubleshooting

| What you see | What to check |
|---|---|
| Upload fails | Take the D1 mini out of the board. Use a USB cable that carries data |
| 3 + 3 flashes at the start | No card found. Check the card, its six wires, and the GND wire in 2J |
| Lamps flash once, then stay dark | Resolder DIN on the TLC5947 |
| D1 mini does not start | Resolder the BCLK wire on D8 (2D → 13H). Check that /OE does not go to D3 |
| Hiss instead of sound | Resolder LRC, BCLK and DIN on the amplifier |
| No sound at all | Measure 5 V between VIN and GND of the amplifier. If it is low, resolder 18J → J+ 18 |
| Restarts when the music starts | Use a real 5 V 2 A charger |
| 10 flashes after a long press | The Wi-Fi could not start. Unplug, wait and try again |
| Wi-Fi drops after a few seconds | Load the newest program. The Mapping tab then shows why the chip restarted |
| The mode changes by itself | Shorten the button wires and check 7A |

The Serial Monitor stays empty: the TX pin is used for the card.
