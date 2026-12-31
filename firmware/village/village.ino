/*
  Winter village lights and sound  -  Wemos D1 mini (ESP8266), version 2
  ----------------------------------------------------------------------
  The D1 mini now plays the MP3 files itself, from its own microSD card,
  through a MAX98357A I2S amplifier. No DFPlayer any more.

  Wiring
    TLC5947 (Adafruit)  LAT=D0  DIN=D1  CLK=D2   GND, V+ = 5 V
                        (/OE NOT connected: a wire to D3 can stop the D1 mini starting)
    MAX98357A           BCLK=D8  LRC=D4  DIN=RX          GND, VIN = 5 V
                        (GAIN and SD not connected; speaker on its + and - terminals)
    microSD module      SCK=D5  MISO=D6  MOSI=D7  CS=TX   GND, 3V3 = 3.3 V
                        (3.3 V-only module: NEVER connect it to 5 V)
    Push button         between A0 and 3V3 (no resistor)
  Because TX is the SD card's CS, the Serial Monitor is not used.
  If an upload fails, take the D1 mini out of the board and upload on its own.

  Arduino IDE settings
    Board: LOLIN(WEMOS) D1 R2 & mini      CPU Frequency: 160 MHz
    Libraries (Library Manager): ESP8266Audio (Earle F. Philhower),
                                 Adafruit TLC5947

  microSD card (FAT32, 32 GB or less), all files are managed from the setup page:
    /village/config.txt   the item list: order, LED, sound, effect, brightness
    /village/mode.txt     the last mode chosen with the button
    /sounds/<name>.mp3    the sound library (one effect per item, any name)
    /orch/01.mp3 .. 20.mp3  the orchestra: track N plays when N items are lit
    /orch/finale.mp3      the finale: a medley of 5 tunes, each with its own light pattern
    /concert/list.txt     the carols of the concert in playing order, with the timing for their lights
    /concert/<name>.mp3   the carols; an MP3 that is not in list.txt is played after them, with the normal sparkle

  Button
    short press: off -> fixed lights -> light show -> light + sound -> concert -> off ...
                 (concert = the medley and then all carols; press twice quickly for the next one)
                 (the LEDs flash 1, 2, 3 or 4 times; the mode is saved on the card)
    long press (2 s): setup Wi-Fi "Winterdorp", password "kerstdorp",
                 page at http://192.168.4.1 (opens by itself on most phones)
*/
#include <ESP8266WiFi.h>
#include <ESP8266WebServer.h>
#include <SPI.h>
#include <SDFS.h>
#include <Adafruit_TLC5947.h>
#include <AudioFileSourceFS.h>
#include <AudioGeneratorMP3.h>
#include <AudioOutputI2S.h>
#include "page.h"

// ---------------- settings you may change ----------------
const char* AP_SSID = "Winterdorp";
const char* AP_PASS = "kerstdorp";          // 8 characters or more
const uint32_t LONG_PRESS_MS = 2000;
const uint32_t SETUP_TIMEOUT_MS = 15UL * 60 * 1000;
const float MAX_GAIN = 0.8f;                 // volume 30 = this gain; protects the 1 W speaker
const uint32_t FADE_OUT_MS = 3000, PAUSE_MS = 10000, FADE_IN_MS = 700;
const uint32_t SFX_MAX_MS = 8000;            // an effect longer than this is cut
const uint32_t FINALE_MAX_MS = 15UL * 60 * 1000;   // a safety limit: normally the music ends by itself
const uint32_t GAP_MS = 2500;                // quiet moment between two carols of the concert

// ---------------- pins ----------------
const uint8_t PIN_LAT = D0, PIN_DIN = D1, PIN_CLK = D2;
const uint8_t PIN_SD_CS = 1;                 // TX pin
// I2S uses fixed pins: BCLK = D8 (GPIO15), LRC = D4 (GPIO2), DIN = RX (GPIO3)

Adafruit_TLC5947 tlc(1, PIN_CLK, PIN_DIN, PIN_LAT);

// Sound output that also remembers how loud the sound is right now, so the lights can follow it
class VillageOut : public AudioOutputI2S {
  public:
    uint32_t heardN = 0; int heardPeak = 0;   // since the last file was started: used by the check on the setup page
    int peak = 0;                      // loudest point since the lights were last updated (0-32767)
    bool ConsumeSample(int16_t sample[2]) override {
      int v = abs((int)sample[0]);     // measured before the volume setting: quiet volume still gives full flicker
      if (!AudioOutputI2S::ConsumeSample(sample)) return false;   // buffer full: the same sample comes again
      if (v > peak) peak = v;
      if (v > heardPeak) heardPeak = v;
      heardN++;
      return true;
    }
};
VillageOut* out;
AudioGeneratorMP3* mp3;
AudioFileSourceFS* src = nullptr;
bool sdOk = false;
bool setupMode = false;
ESP8266WebServer server(80);

// One carol of the concert. Defined up here, because the Arduino IDE needs it before the first function.
struct Song { char file[33]; uint8_t fx, bar; float t0, beat, tutti, end; };   // times in seconds; bar = beats per bar

// Starts the card. Tries three times, the last times slower: that helps with longer or imperfect wires.
// Each failed try blocks the chip for 2 s, so with the setup Wi-Fi on there is only one try: more would drop the phone.
bool startCard(uint8_t tries) {
  const uint32_t speed[3] = {10000000, 4000000, 1000000};
  for (uint8_t k = 0; k < tries; k++) {
    SDFSConfig cfg; cfg.setCSPin(PIN_SD_CS); cfg.setSPI(speed[k]); cfg.setAutoFormat(false);
    SDFS.setConfig(cfg);
    if (SDFS.begin()) return true;
    SDFS.end(); delay(100);
  }
  return false;
}

// ---------------- configuration ----------------
#define MAX_ITEMS 24
#define NO_LED 255
enum Fx : uint8_t { FX_STEADY, FX_CANDLE, FX_BREATHE, FX_TWINKLE, FX_BLINK, FX_COUNT };
struct Item { char name[33]; char sound[33]; uint8_t led, fx, bri; };
// follow: 0 = lights do not follow the sound, 1 = an object follows its own sound,
//         2 = the same, and all lit objects also move gently with the orchestra
struct Settings { uint8_t vol; uint8_t orchSec; uint16_t holdSec; uint8_t follow; };
Item items[MAX_ITEMS];
uint8_t nItems = 0;
Settings S = {24, 0, 60, 2};
const char* CFG_PATH = "/village/config.txt";
const char* MODE_PATH = "/village/mode.txt";

// How the lamps are soldered (29 Dec 2026): object 1 is on OUT 23, object 2 on OUT 22, and so on.
// OUT 0, 1, 2 and 15 are free.
const uint8_t WIRING[20] = {23, 22, 21, 10, 4, 5, 6, 7, 8, 9, 12, 14, 3, 13, 16, 17, 18, 11, 20, 19};

void loadDefaults() {
  const char* names[20] = {"Kerstboom", "AH Zaans huisje", "Lurpak bakkerij", "Allerhande restaurant",
    "Elovena molen", "Reuzenrad", "Draaimolen", "Chocomel kraam", "Nescafe koffiebranderij", "AH Bezorgbus",
    "AH to go koffiekraam", "Stella Artois chalet", "Dreft B&B", "Dr. Oetker pizzeria", "Koopmans oliebollenkraam",
    "Arla boerderij", "Gall & Gall slijterij", "M&M bioscoop", "Care spa", "Stoomtrein"};
  const char* sounds[20] = {"kerstboom", "zaans_huisje", "lurpak", "allerhande", "elovena_molen", "reuzenrad",
    "draaimolen", "chocomel", "nescafe", "bezorgbus", "ah_to_go", "stella", "dreft", "dr_oetker", "koopmans",
    "arla", "gall_gall", "bioscoop", "care_spa", "stoomtrein"};
  const uint8_t fx[20] = {FX_TWINKLE, FX_CANDLE, FX_CANDLE, FX_CANDLE, FX_BREATHE, FX_BREATHE, FX_BREATHE,
    FX_CANDLE, FX_CANDLE, FX_BLINK, FX_CANDLE, FX_CANDLE, FX_STEADY, FX_CANDLE, FX_CANDLE,
    FX_STEADY, FX_CANDLE, FX_STEADY, FX_BREATHE, FX_STEADY};
  nItems = 20;
  for (uint8_t i = 0; i < nItems; i++) {
    strlcpy(items[i].name, names[i], sizeof(items[i].name));
    snprintf(items[i].sound, sizeof(items[i].sound), "%s.mp3", sounds[i]);
    items[i].led = WIRING[i]; items[i].fx = fx[i]; items[i].bri = 80;
  }
  S = {24, 0, 60, 2};
}

// Text format (one item per line, in lighting order):
//   V4 <volume 0-30> <music seconds between the objects, 0 = none> <hold seconds> <lights follow sound 0-2>
//   <led> <effect> <brightness> <sound file or -> <name>
String configText() {
  String t = "V4 " + String(S.vol) + " " + String(S.orchSec) + " " + String(S.holdSec) + " " + String(S.follow) + "\n";
  for (uint8_t i = 0; i < nItems; i++)
    t += String(items[i].led) + " " + items[i].fx + " " + items[i].bri + " " +
         (items[i].sound[0] ? items[i].sound : "-") + " " + items[i].name + "\n";
  return t;
}

// keeps a-z 0-9 _ - and one .mp3 at the end; returns "" if nothing usable
String cleanName(String n) {
  int slash = n.lastIndexOf('/'); if (slash >= 0) n = n.substring(slash + 1);
  n.toLowerCase();
  if (n.endsWith(".mp3")) n = n.substring(0, n.length() - 4);
  String o;
  for (unsigned i = 0; i < n.length() && o.length() < 28; i++) {
    char c = n[i];
    if ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_' || c == '-') o += c;
    else if (c == ' ' || c == '.') o += '_';
  }
  if (!o.length()) return "";
  return o + ".mp3";
}

bool oldMusic = false;                 // true after reading a V2 or V3 file: Jingle Bells after every object
bool oldWiring = false;                // true after reading a V2 file: made before the lamps were soldered
bool parseConfig(const String& text, String& err) {
  Item tmp[MAX_ITEMS]; uint8_t n = 0; Settings s = S; bool head = false;
  int pos = 0;
  while (pos < (int)text.length()) {
    int nl = text.indexOf('\n', pos); if (nl < 0) nl = text.length();
    String line = text.substring(pos, nl); line.trim(); pos = nl + 1;
    if (!line.length()) continue;
    if (!head) {
      int ver, v, o, h, fl = 2;               // an older file without the 4th number still works
      if (sscanf(line.c_str(), "V%d %d %d %d %d", &ver, &v, &o, &h, &fl) < 4 || ver < 2 || ver > 4) { err = "first line is not a V4 header"; return false; }
      oldWiring = ver == 2; oldMusic = ver < 4;
      if (v < 0 || v > 30 || o < 0 || o > 32 || h < 0 || h > 3600 || fl < 0 || fl > 2) { err = "settings out of range"; return false; }
      s = {(uint8_t)v, (uint8_t)o, (uint16_t)h, (uint8_t)fl}; head = true; continue;
    }
    if (n >= MAX_ITEMS) { err = "too many items"; return false; }
    int led, fx, bri, used = 0; char snd[40];
    if (sscanf(line.c_str(), "%d %d %d %39s %n", &led, &fx, &bri, snd, &used) != 4 || used == 0) { err = "bad line: " + line; return false; }
    if (!((led >= 0 && led <= 23) || led == NO_LED) || fx < 0 || fx >= FX_COUNT || bri < 0 || bri > 100) { err = "value out of range: " + line; return false; }
    tmp[n].led = led; tmp[n].fx = fx; tmp[n].bri = bri;
    if (strcmp(snd, "-") == 0) tmp[n].sound[0] = 0;
    else {
      if (strchr(snd, '/') || strlen(snd) > 32) { err = "bad sound name: " + String(snd); return false; }
      strlcpy(tmp[n].sound, snd, sizeof(tmp[n].sound));
    }
    strlcpy(tmp[n].name, line.c_str() + used, sizeof(tmp[n].name));
    n++;
  }
  if (!head || n == 0) { err = "no items"; return false; }
  for (uint8_t a = 0; a < n; a++) for (uint8_t b = a + 1; b < n; b++)
    if (tmp[a].led != NO_LED && tmp[a].led == tmp[b].led) { err = String("LED output ") + tmp[a].led + " is used twice"; return false; }
  memcpy(items, tmp, sizeof(Item) * n); nItems = n; S = s;
  return true;
}

// An old file on the card: put every object on the output where its lamp is soldered. All other choices stay.
void applyWiring() {
  Item mine[MAX_ITEMS]; uint8_t n = nItems; Settings keep = S; memcpy(mine, items, sizeof(items));
  loadDefaults();                      // items[] now holds the standard list with the right outputs
  bool done[20] = {false};
  for (uint8_t i = 0; i < n; i++) {
    mine[i].led = NO_LED;
    for (uint8_t pass = 0; pass < 2 && mine[i].led == NO_LED; pass++)        // first by name, then by sound
      for (uint8_t k = 0; k < 20; k++)
        if (!done[k] && !strcmp(pass ? mine[i].sound : mine[i].name, pass ? items[k].sound : items[k].name)) {
          mine[i].led = items[k].led; done[k] = true; break;
        }
  }
  memcpy(items, mine, sizeof(items)); nItems = n; S = keep;
  if (S.vol == 18) S.vol = 24;         // the old standard volume was rather soft
}

bool writeText(const char* path, const String& t) {
  if (!sdOk) return false;
  SDFS.mkdir("/village");
  String tmp = String(path) + ".new";
  File f = SDFS.open(tmp, "w"); if (!f) return false;
  size_t w = f.print(t); f.close();
  if (w != t.length()) { SDFS.remove(tmp); return false; }
  SDFS.remove(path);
  return SDFS.rename(tmp, path);
}
bool saveConfig() { return writeText(CFG_PATH, configText()); }
void loadConfig() {
  loadDefaults();
  if (!sdOk) return;
  File f = SDFS.open(CFG_PATH, "r");
  if (!f) { writeText(CFG_PATH, configText()); return; }   // first start: write the defaults
  String t = f.readString(); f.close(); String err;
  if (!parseConfig(t, err)) { loadDefaults(); return; }
  if (oldWiring) applyWiring();
  if (oldMusic) { S.orchSec = 0; saveConfig(); }   // once: no more Jingle Bells between the objects
}

// ---------------- sound ----------------
void stopAudio() {
  if (mp3->isRunning()) mp3->stop();
  if (src) { delete src; src = nullptr; }
}
bool openSound(const String& path) {
  if (!sdOk || !SDFS.exists(path)) return false;
  src = new AudioFileSourceFS(SDFS, path.c_str());
  if (src->isOpen() && src->getSize() > 0) return true;
  delete src; src = nullptr; return false;
}
bool playPath(const String& path) {
  static uint32_t lastRestart = 0;
  stopAudio(); out->heardN = 0; out->heardPeak = 0;
  if (!openSound(path)) {
    if (setupMode) return false;       // never restart the card while the Wi-Fi is on
    // cannot read it: start the card again (once per 30 s at most) and retry
    if (lastRestart && millis() - lastRestart < 30000) return false;
    lastRestart = millis() | 1;
    SDFS.end(); sdOk = startCard(3);
    if (!openSound(path)) return false;
  }
  if (mp3->begin(src, out)) return true;
  stopAudio(); return false;
}
bool audioBusy() { return mp3->isRunning(); }
void audioLoop() {
  if (mp3->isRunning() && !mp3->loop()) { mp3->stop(); if (src) { delete src; src = nullptr; } }
}
void setVolume(uint8_t v) { out->SetGain(constrain(v, 0, 30) / 30.0f * MAX_GAIN); }
String orchPath(uint8_t n) { char b[20]; snprintf(b, sizeof(b), "/orch/%02u.mp3", n); return String(b); }

// ---------------- modes ----------------
enum Mode : uint8_t { M_OFF, M_FIXED, M_LIGHT, M_MUSIC, M_CONCERT, M_COUNT };
Mode mode = M_FIXED;
bool withSound() { return mode == M_MUSIC || mode == M_CONCERT; }
void loadMode() {
  if (!sdOk) return;
  File f = SDFS.open(MODE_PATH, "r"); if (!f) return;
  int m = f.readString().toInt(); f.close();
  if (m >= 0 && m < M_COUNT) mode = (Mode)m;
}
void saveMode() { writeText(MODE_PATH, String((int)mode)); }

// ---------------- LEDs ----------------
float level[MAX_ITEMS], spark[MAX_ITEMS], candle[MAX_ITEMS];
bool lit[MAX_ITEMS];
float masterFade = 1.0;
bool finaleSparkle = false;
int testLed = -1; uint32_t testUntil = 0;

float fxFactor(uint8_t i, uint32_t now) {
  float t = now / 1000.0f;
  switch (items[i].fx) {
    case FX_CANDLE:
      candle[i] += random(-100, 101) / 1000.0f; candle[i] *= 0.93f;
      return constrain(0.78f + candle[i] + random(-30, 31) / 1000.0f, 0.45f, 1.0f);
    case FX_BREATHE: return 0.55f + 0.45f * (0.5f + 0.5f * sinf(t * 2.1f + i));
    case FX_TWINKLE:
      if (random(1000) < 25) spark[i] = 1.0f;
      spark[i] *= 0.88f; return 0.6f + 0.4f * spark[i];
    case FX_BLINK: return ((now / 600) % 2) ? 1.0f : 0.25f;
    default: return 1.0f;
  }
}
uint16_t gammaPwm(float x) { x = constrain(x, 0.0f, 1.0f); return (uint16_t)(x * x * 4095.0f); }

// How loud is the sound now, compared with the loudest part of the last seconds? 0 = silent, 1 = loud.
// Rises at once and falls a little slower, so the lights flicker and do not flash hard.
int soundItem = -1;                    // the object whose own sound is playing, -1 = orchestra or nothing
float soundLevel() {
  static float env = 0, top = 3000;
  float p = out->peak; out->peak = 0;
  if (!audioBusy()) { env = 0; top = 3000; return 0; }
  top = max(max(p, top * 0.995f), 3000.0f);
  env = max(p / top, env * 0.80f);
  return env;
}

// ---------------- light patterns for the finale medley ----------------
// The medley finale.mp3 (30 Dec 2026) has five tunes, each with its own light pattern. The time comes from the
// sound that was really played, so lights and music stay together. Any other finale.mp3 gets the normal sparkle.
const uint32_t MEDLEY_BYTES = 1388086;   // size of the medley file: this is how the program recognises it
bool medley = false;                     // the medley is playing now
// 1 at the moment of a note, then fading to 0 in "len" beats
float hit(float since, float len) { if (since < 0 || since >= len) return 0; float x = 1 - since / len; return x * x; }

// brightness 0-1 of object i (of n) at t seconds in the medley
float medleyLight(uint8_t i, uint8_t n, float t) {
  if (t < 17.53f) {                      // 1. Carol of the Bells: four bells, more houses join every 4 bars
    float b = t / 0.33708f;              // beats, 3 in a bar
    if (b >= 48) return 0.15f + 0.85f * hit(b - 48, 4);
    uint8_t bar = b / 3; float in = b - bar * 3;
    if (i >= n * (bar / 4 + 1) / 4) return 0;
    const float at[4] = {0, 1, 1.5f, 2};
    float since = in - at[i % 4]; if (since < 0) since += 3;
    return 0.15f + 0.85f * hit(since, 1.6f);
  }
  if (t < 32.98f) {                      // 2. Sugar Plum Fairy: every note lights the next house
    float b = (t - 17.53f) / 0.75f;
    if (b < 4) return 0.12f + 0.35f * hit(b * 2 - (int)(b * 2), 0.9f) * (((int)(b * 2) + i) % 2);   // plucked strings
    b -= 4;
    if (b >= 16) return 0.10f;
    bool second = b >= 8; if (second) b -= 8;
    const float at[20] = {.5f, .75f, 1, 1.5f, 2, 2.5f, 3, 3.25f, 3.5f, 4, 4.25f, 4.5f, 5, 5.25f, 5.5f, 6, 6.25f, 6.5f, 6.75f, 7};
    float v = 0;
    for (uint8_t k = 0; k < 20; k++)
      if (k == i % 20 || (second && 19 - k == i % 20)) v = max(v, hit(b - at[k], 1.4f));   // second time: from both ends
    return 0.10f + 0.90f * v;
  }
  if (t < 46.64f) {                      // 3. Ave Maria: a slow wave of light through the village
    float b = (t - 32.98f) / 1.2766f;
    return 0.50f - 0.32f * cosf(b * 1.5708f - i * 6.2832f / n);
  }
  if (t < 66.21f) {                      // 4. Silent Night: the first object (the tree) shines, the houses sway softly
    float b = (t - 46.64f) / 0.43478f;
    if (i == 0) return min(1.0f, 0.4f + b / 10);
    float sway = 0.5f + 0.5f * cosf(b * 1.0472f + (i % 2) * 3.1416f);   // one bar this half, one bar the other
    return 0.22f + 0.008f * b * 0.5f + 0.30f * sway;
  }
  float b = (t - 66.21f) / 0.47619f;     // 5. Auld Lang Syne: odd and even houses dance on the beat
  if (b < 32.5f) {
    int k = b; return 0.20f + 0.80f * hit(b - k, 1.3f) * ((k + i) % 2) + 0.35f * hit(b - k, 1) * ((k + i + 1) % 2) * (k % 4 == 1);
  }
  return max(0.55f, 1.0f - (b - 32.5f) / 24);   // the big last chord: everything on (renderLeds adds the sparkle)
}

// ---------------- light patterns for the carols ----------------
Song song;                               // the carol that is playing
bool songOn = false;                     // true: "song" is playing and has its own light pattern
const uint8_t SONG_FX = 6;
float frac(float x) { return x - floorf(x); }

// brightness 0-1 of object i (of n) at t seconds in the carol
float songLight(const Song& s, uint8_t i, uint8_t n, float t) {
  if (t >= s.end) return max(0.55f, 1.0f - (t - s.end) / 12);          // last chord: everything on
  float b = (t - s.t0) / s.beat;                                       // beats since the tune started
  if (b < 0) return i <= n * t / s.t0 ? 0.30f : 0.0f;                  // introduction: the houses wake up one by one
  bool big = s.tutti > 0 && t >= s.tutti;                              // the full orchestra plays
  uint32_t k = b; float in = b - k, v, pos = float(i) / n;
  switch (s.fx) {
    case 0:                                                            // a slow wave through the village
      v = 0.5f - 0.5f * cosf(6.2832f * (b / (2 * s.bar) - pos)); v = 0.16f + (big ? 0.80f : 0.50f) * v; break;
    case 1:                                                            // odd and even houses dance on the beat
      v = 0.18f + ((k + i) % 2 ? (big ? 0.82f : 0.60f) : (big && k % s.bar == 0 ? 0.40f : 0.0f)) * hit(in, 1.3f); break;
    case 2: {                                                          // lights march through the village, two with the full orchestra
      float d = frac(b * 2 / n - pos) * n; if (big) d = min(d, frac(b * 2 / n - pos + 0.5f) * n);
      v = 0.14f + 0.86f * hit(d, big ? 5 : 4); break;
    }
    case 3:                                                            // the tree shines, the houses sway like candles
      if (i == 0) v = big ? 1.0f : 0.75f;
      else v = 0.20f + (big ? 0.55f : 0.32f) * (0.5f + 0.5f * cosf(3.1416f * b / s.bar + (i % 3) * 2.0944f));
      break;
    case 4: {                                                          // bells: four groups in turn
      float d = in + (k + 4 - i % 4) % 4;
      v = 0.15f + 0.85f * hit(d, big ? 2.6f : 1.5f); break;
    }
    default: {                                                         // party: other houses on every beat
      uint32_t h = (k * 2654435761u) ^ ((i + 1) * 40503u * (k + 7)); h ^= h >> 13; h *= 1274126177u; h ^= h >> 16;
      v = 0.16f + 0.84f * hit(in, 1.4f) * (h % 100 < (big ? 60 : 35)); break;
    }
  }
  return v;
}

void renderLeds(uint32_t now) {
  static uint32_t last = 0;
  if (now - last < (setupMode ? 50u : 20u)) return;
  float dt = (now - last) / (float)FADE_IN_MS; last = now;
  uint16_t pwm[24] = {0};
  float snd = soundLevel();
  bool follow = S.follow && withSound() && audioBusy();
  bool show = medley && withSound() && audioBusy();
  bool carol = songOn && withSound() && audioBusy();
  float at = out->heardN / 44100.0f;                                        // where we are in the medley, in seconds
  for (uint8_t i = 0; i < nItems; i++) {
    float v;
    if (setupMode) v = 0.12f + 0.1f * sinf(now / 600.0f);                   // soft breathing = setup Wi-Fi is on
    else {
      level[i] = constrain(level[i] + (lit[i] ? dt : -dt), 0.0f, 1.0f);
      bool plain = mode == M_FIXED;
      float f = plain ? 1.0f : fxFactor(i, now);
      if (follow && i == soundItem) f = 0.25f + 0.75f * snd;                              // its own sound: strong
      else if (follow && soundItem < 0 && S.follow == 2) f *= 0.60f + 0.40f * snd;        // orchestra: gentle
      v = level[i] * (items[i].bri / 100.0f) * f * masterFade;
      if (show) v = medleyLight(i, nItems, at) * (items[i].bri / 100.0f) * masterFade;
      if (carol) v = songLight(song, i, nItems, at) * (items[i].bri / 100.0f) * masterFade;
      if (finaleSparkle && (carol ? at >= song.end : !show || at > 81.7f) && lit[i] && random(1000) < 60) v = items[i].bri / 100.0f;
    }
    if (items[i].led < 24) pwm[items[i].led] = max(pwm[items[i].led], gammaPwm(v));
  }
  if (testLed >= 0) {
    if ((int32_t)(now - testUntil) > 0) testLed = -1;
    else { for (auto& p : pwm) p = 0; pwm[testLed] = 4095; }
  }
  for (uint8_t c = 0; c < 24; c++) tlc.setPWM(c, pwm[c]);
  tlc.write();
}
void flashAll(uint8_t times) {
  for (uint8_t k = 0; k < times; k++) {
    for (uint8_t c = 0; c < 24; c++) tlc.setPWM(c, 1500);
    tlc.write(); delay(150);
    for (uint8_t c = 0; c < 24; c++) tlc.setPWM(c, 0);
    tlc.write(); delay(150);
  }
}

// ---------------- the show ----------------
enum Phase : uint8_t { P_ADD, P_FINALE, P_GAP, P_HOLD, P_FADE, P_PAUSE };
Phase phase = P_PAUSE; uint8_t step = 0; uint32_t phaseStart = 0, orchStart = 0; bool orchStarted = false;

void allOff() { for (uint8_t i = 0; i < MAX_ITEMS; i++) lit[i] = false; finaleSparkle = false; medley = songOn = false; }
void allOn() { for (uint8_t i = 0; i < nItems; i++) lit[i] = true; finaleSparkle = false; masterFade = 1.0; }
void lightItem(uint8_t i) {
  lit[i] = true; soundItem = -1;
  if (mode == M_MUSIC && items[i].sound[0] && playPath(String("/sounds/") + items[i].sound)) soundItem = i;
}
void startShow() {
  allOff(); masterFade = 1.0; step = 0; phase = P_ADD; phaseStart = millis(); orchStarted = false;
  lightItem(0);
}
// Finds carol number n: first the ones in /concert/list.txt, then all other MP3s in that folder.
bool songAt(uint16_t n, Song& s) {
  if (!sdOk) return false;
  String all;
  File f = SDFS.open("/concert/list.txt", "r");
  if (f) { all = f.readString(); f.close(); }
  int pos = 0;
  while (pos < (int)all.length()) {
    int nl = all.indexOf('\n', pos); if (nl < 0) nl = all.length();
    String line = all.substring(pos, nl); pos = nl + 1;
    int fx, beat1000, bar; long t0, tutti, end; char file[40];
    if (sscanf(line.c_str(), "%39s %d %ld %d %d %ld %ld", file, &fx, &t0, &beat1000, &bar, &tutti, &end) != 7) continue;
    if (strlen(file) > 32 || t0 < 1 || beat1000 < 100000 || bar < 1 || !SDFS.exists(String("/concert/") + file)) continue;
    if (n--) continue;
    strlcpy(s.file, file, sizeof(s.file)); s.fx = fx; s.bar = bar;
    s.t0 = t0 / 1000.0f; s.beat = beat1000 / 1000000.0f; s.tutti = tutti / 1000.0f; s.end = end / 1000.0f;
    return true;
  }
  Dir d = SDFS.openDir("/concert");
  while (d.next()) {
    yield();
    if (d.isDirectory()) continue;
    String name = d.fileName(), low = name; low.toLowerCase();
    if (!low.endsWith(".mp3") || name[0] == '.' || name.length() > 32 || all.indexOf(name + " ") >= 0) continue;
    if (n--) continue;
    strlcpy(s.file, name.c_str(), sizeof(s.file)); s.fx = 255;
    return true;
  }
  return false;
}
uint16_t songNo = 0;                     // what the next finale plays: 0 = the medley, 1 = the first carol, ...
void playNext() {
  medley = songOn = false;
  if (songNo && songAt(songNo - 1, song)) {
    songNo++;
    songOn = playPath(String("/concert/") + song.file) && song.fx < SONG_FX;
  } else {
    songNo = 1;
    medley = playPath("/orch/finale.mp3") && src->getSize() == MEDLEY_BYTES;
  }
}
void startFinale() {
  phase = P_FINALE; phaseStart = millis(); finaleSparkle = true; soundItem = -1;
  if (withSound()) playNext();
}
void startConcert() { allOn(); startFinale(); }   // everything on and straight to the music
void applyMode() {
  stopAudio(); masterFade = 1.0;
  if (mode == M_OFF) allOff();
  else if (mode == M_FIXED) allOn();
  else if (mode == M_CONCERT) { songNo = 0; startConcert(); }
  else startShow();
}

void runShow(uint32_t now) {
  bool music = withSound();
  uint32_t el = now - phaseStart;
  switch (phase) {
    case P_ADD: {
      bool next;
      if (music && !S.orchSec) next = (el >= 2800 && !audioBusy()) || el >= SFX_MAX_MS;   // only the own sound
      else if (music) {
        if (!orchStarted && ((el >= 1500 && !audioBusy()) || el >= SFX_MAX_MS)) {
          orchStarted = true; orchStart = now; soundItem = -1;
          playPath(orchPath(min<uint8_t>(step + 1, 20)));
        }
        next = orchStarted && now - orchStart >= S.orchSec * 1000UL;
      } else next = el >= 3000 + S.orchSec * 1000UL;
      if (next) {
        step++; phaseStart = now; orchStarted = false;
        if (step >= nItems) startFinale(); else lightItem(step);
      }
      break;
    }
    case P_FINALE:
      if ((music && el > 1000 && !audioBusy()) || el >= (music ? FINALE_MAX_MS : 20000UL)) {
        stopAudio(); finaleSparkle = false; medley = songOn = false; phase = P_HOLD; phaseStart = now;
        Song next;
        if (mode == M_CONCERT) { if (songAt(songNo - 1, next)) phase = P_GAP; else songNo = 0; }   // after the last carol: a longer pause
      }
      break;
    case P_GAP:
      if (el >= GAP_MS) startFinale();
      break;
    case P_HOLD:
      if (el >= S.holdSec * 1000UL) { phase = P_FADE; phaseStart = now; }
      break;
    case P_FADE:
      masterFade = 1.0f - (float)el / FADE_OUT_MS;
      if (el >= FADE_OUT_MS) { allOff(); masterFade = 1.0f; for (auto& l : level) l = 0; phase = P_PAUSE; phaseStart = now; }
      break;
    case P_PAUSE:
      if (el >= PAUSE_MS) { if (mode == M_CONCERT) startConcert(); else startShow(); }
      break;
  }
}

// ---------------- button on A0 (to 3V3) ----------------
// returns 1 = short press (on release), 2 = long press (after 2 s, while held), 3 = pressed twice (only in the concert)
uint8_t button() {
  static uint32_t lastRead = 0, t0 = 0, lastChange = 0, clickAt = 0;
  static bool raw = false, down = false, fired = false;
  if (setupMode) return 0;               // never read A0 while the Wi-Fi is on: it can break the connection
  uint32_t now = millis();
  if (now - lastRead >= 20) {
    lastRead = now;
    bool r = analogRead(A0) > 600;
    if (r != raw) { raw = r; lastChange = now; }
  }
  if (now - lastChange < 40) return 0;   // debounce
  if (raw && !down) { down = true; fired = false; t0 = now; }
  if (down && !fired && now - t0 >= LONG_PRESS_MS) { fired = true; clickAt = 0; return 2; }
  if (!raw && down) {
    down = false;
    if (!fired) {
      if (mode != M_CONCERT) return 1;
      if (clickAt) { clickAt = 0; return 3; }
      clickAt = now ? now : 1;                 // wait a moment: is there a second press?
    }
  }
  if (clickAt && !down && now - clickAt >= 450) { clickAt = 0; return 1; }
  return 0;
}

// ---------------- setup Wi-Fi and web page ----------------
uint32_t setupLastUse = 0;
String crashText;                       // why the chip restarted by itself, shown on the page
const IPAddress AP_IP(192, 168, 4, 1);
bool pendingStop = false; uint32_t stopAt = 0;

// The web page itself is in page.h (second tab in the Arduino IDE)

String jsonStr(const String& s) {
  String o = "\"";
  for (unsigned i = 0; i < s.length(); i++) { char c = s[i]; if (c == '"' || c == '\\') o += '\\'; if ((uint8_t)c >= 32) o += c; }
  return o + "\"";
}
bool dirOk(const String& d) { return d == "sounds" || d == "orch" || d == "concert"; }
void touch() { setupLastUse = millis(); }

void handleRoot() { touch(); server.send_P(200, "text/html", PAGE); }
void handleGetCfg() { touch(); server.send(200, "text/plain", configText()); }
void handleDefaults() {
  touch();
  Item keep[MAX_ITEMS]; uint8_t kn = nItems; Settings ks = S; memcpy(keep, items, sizeof(items));
  loadDefaults(); String t = configText();
  memcpy(items, keep, sizeof(items)); nItems = kn; S = ks;
  server.send(200, "text/plain", t);
}
void handlePostCfg() {
  touch(); String err;
  if (!parseConfig(server.arg("plain"), err)) { server.send(400, "text/plain", err); return; }
  if (!saveConfig()) { server.send(500, "text/plain", "could not write to the microSD card"); return; }
  server.send(200, "text/plain", "ok");
  pendingStop = true; stopAt = millis() + 1500;
}
void handleFiles() {
  touch();
  String dir = server.arg("dir");
  String j = String("{\"sd\":") + (sdOk ? "true" : "false");
  // no free-space figure: counting it on a big card blocks the chip for seconds and makes it restart
  j += ",\"files\":[";
  if (sdOk && dirOk(dir)) {
    Dir d = SDFS.openDir("/" + dir); bool first = true;
    while (d.next()) {
      yield();
      if (d.isDirectory()) continue;
      String n = d.fileName(); String l = n; l.toLowerCase();
      if (!l.endsWith(".mp3")) continue;
      if (!first) j += ",";
      first = false;
      j += "{\"n\":" + jsonStr(n) + ",\"s\":" + String((uint32_t)d.fileSize()) + "}";
    }
  }
  server.send(200, "application/json", j + "]}");
}
File upFile; String upFinal, upTmp; bool upOk = false; String upErr;
void handleUpload() {
  HTTPUpload& up = server.upload(); touch();
  if (up.status == UPLOAD_FILE_START) {
    stopAudio(); upOk = false; upErr = "";
    String dir = server.arg("dir");
    String name = cleanName(server.hasArg("name") ? server.arg("name") : up.filename);
    if (!sdOk) { upErr = "no microSD card"; return; }
    if (!dirOk(dir) || !name.length()) { upErr = "not an MP3 file name"; return; }
    SDFS.mkdir("/" + dir);
    upFinal = "/" + dir + "/" + name; upTmp = upFinal + ".part";
    upFile = SDFS.open(upTmp, "w"); upOk = (bool)upFile;
    if (!upOk) upErr = "could not write to the card";
  } else if (up.status == UPLOAD_FILE_WRITE) {
    if (upOk && upFile.write(up.buf, up.currentSize) != up.currentSize) { upOk = false; upErr = "card full?"; }
  } else if (up.status == UPLOAD_FILE_END) {
    if (upFile) upFile.close();
    if (upOk) { SDFS.remove(upFinal); upOk = SDFS.rename(upTmp, upFinal); if (!upOk) upErr = "could not rename"; }
    else if (upTmp.length()) SDFS.remove(upTmp);
  } else if (up.status == UPLOAD_FILE_ABORTED) {
    if (upFile) upFile.close();
    if (upTmp.length()) SDFS.remove(upTmp);
    upOk = false; upErr = "upload interrupted";
  }
}
void handleUploadDone() { touch(); server.send(upOk ? 200 : 500, "text/plain", upOk ? "ok" : upErr); }
void handleDelete() {
  touch(); String dir = server.arg("dir"), name = server.arg("name");
  if (!sdOk || !dirOk(dir) || !name.length() || name.indexOf('/') >= 0) { server.send(400, "text/plain", "bad request"); return; }
  stopAudio();
  server.send(SDFS.remove("/" + dir + "/" + name) ? 200 : 404, "text/plain", "ok");
}
void handlePlay() {
  touch(); String dir = server.arg("dir"), name = server.arg("name");
  int vol = server.arg("vol").toInt();
  if (vol >= 0 && vol <= 30) setVolume(vol);
  bool ok = dirOk(dir) && name.indexOf('/') < 0 && playPath("/" + dir + "/" + name);
  server.send(ok ? 200 : 404, "text/plain", ok ? "ok" : "not found");
}
// what really went to the amplifier since the last play: used by "Check all lamps and sounds"
void handleHeard() {
  touch();
  server.send(200, "application/json", String("{\"n\":") + out->heardN + ",\"peak\":" + out->heardPeak + "}");
}
void handleStatus() {
  touch();
  server.send(200, "application/json", String("{\"sd\":") + (sdOk ? "true" : "false") + ",\"crash\":" + jsonStr(crashText) + ",\"heap\":" + ESP.getFreeHeap() + "}");
}
// half a second of tone made by the chip itself: tests amplifier and speaker without the card
void handleBeep() {
  touch(); stopAudio();
  server.send(200, "text/plain", "ok");
  setVolume(S.vol); out->SetRate(44100); out->begin();
  int16_t s[2];
  for (uint32_t n = 0; n < 22050; n++) {
    uint32_t t0 = millis();
    do { s[0] = s[1] = (n % 100 < 50) ? 9000 : -9000; if (out->ConsumeSample(s)) break; yield(); } while (millis() - t0 < 100);
    if (n % 256 == 0) yield();
  }
  out->stop();
}
void handleStop() { touch(); stopAudio(); server.send(200, "text/plain", "ok"); }
void handleTest() {
  touch(); int led = server.arg("led").toInt();
  if (led >= 0 && led < 24) { testLed = led; testUntil = millis() + 5000; }
  server.send(200, "text/plain", "ok");
}
void handleQuit() { server.send(200, "text/plain", "ok"); pendingStop = true; stopAt = millis() + 1500; }
void handleNotFound() {   // captive portal: every other address goes to the setup page
  server.sendHeader("Location", String("http://") + AP_IP.toString() + "/", true);
  server.send(302, "text/plain", "");
}

// The setup Wi-Fi always starts from a fresh restart: long press -> note in the chip's memory -> restart -> Wi-Fi on.
// The note stays while the Wi-Fi is on. If the chip crashes, it sees the note, opens the Wi-Fi again and tells why on the page.
const uint32_t SETUP_MAGIC = 0x57445250, SETUP_ON = 0x57445300;   // SETUP_ON + number of crashes
void note(uint32_t m) { ESP.rtcUserMemoryWrite(64, &m, sizeof(m)); }
void askSetup() { note(SETUP_MAGIC); delay(50); ESP.restart(); }   // restart into setup mode
bool setupAsked() {
  uint32_t m = 0; ESP.rtcUserMemoryRead(64, &m, sizeof(m));
  if (m == SETUP_MAGIC) { note(SETUP_ON); return true; }
  uint32_t why = ESP.getResetInfoPtr()->reason;                    // 1-4: the chip restarted by itself, 0/5/6: power or reset
  if (m >= SETUP_ON && m < SETUP_ON + 3 && why >= 1 && why <= 4) {
    note(m + 1);
    crashText = ESP.getResetReason() + ", cause " + ESP.getResetInfoPtr()->exccause + ", at " + String(ESP.getResetInfoPtr()->epc1, HEX);
    return true;
  }
  note(0); return false;
}
bool startAP() {
  WiFi.persistent(false);
  WiFi.mode(WIFI_AP);
  WiFi.setOutputPower(15);             // enough for one room, and gentler on the power supply
  WiFi.softAPConfig(AP_IP, AP_IP, IPAddress(255, 255, 255, 0));
  return WiFi.softAP(AP_SSID, AP_PASS);
}
void stopSetup() {                      // back to the village: restart with the saved settings
  stopAudio(); allOff();
  server.stop(); note(0);
  delay(50); ESP.restart();
}

// ---------------- main ----------------
void setup() {
  bool wantSetup = setupAsked();
  bool apOk = wantSetup ? startAP() : false;                   // Wi-Fi first, like the test program
  if (!wantSetup) { WiFi.persistent(false); WiFi.mode(WIFI_OFF); }   // no Wi-Fi in normal use
  randomSeed(ESP.getCycleCount());

  tlc.begin(); for (uint8_t c = 0; c < 24; c++) tlc.setPWM(c, 0);
  tlc.write();                          // all LEDs off as early as possible

  sdOk = startCard(wantSetup ? 1 : 3);

  out = new VillageOut();          // BCLK D8, LRC D4, DIN RX
  mp3 = new AudioGeneratorMP3();

  loadConfig(); loadMode(); setVolume(S.vol);
  if (!sdOk) { flashAll(3); delay(400); flashAll(3); }   // 3 + 3 flashes = no microSD card (lights only)

  server.on("/", HTTP_GET, handleRoot);
  server.on("/api/config", HTTP_GET, handleGetCfg);
  server.on("/api/config", HTTP_POST, handlePostCfg);
  server.on("/api/defaults", HTTP_GET, handleDefaults);
  server.on("/api/files", HTTP_GET, handleFiles);
  server.on("/api/upload", HTTP_POST, handleUploadDone, handleUpload);
  server.on("/api/delete", HTTP_POST, handleDelete);
  server.on("/api/play", HTTP_POST, handlePlay);
  server.on("/api/status", HTTP_GET, handleStatus);
  server.on("/api/beep", HTTP_POST, handleBeep);
  server.on("/api/heard", HTTP_GET, handleHeard);
  server.on("/api/stop", HTTP_POST, handleStop);
  server.on("/api/test", HTTP_POST, handleTest);
  server.on("/api/quit", HTTP_POST, handleQuit);
  server.onNotFound(handleNotFound);

  if (wantSetup && apOk) {
    setupMode = true; touch(); allOff();
    server.begin();                     // no captive-portal DNS: the iPhone pop-up made the phone leave the network
  } else {
    if (wantSetup) flashAll(10);        // 10 flashes = the Wi-Fi could not start
    applyMode();                        // start in the mode used last time
  }
}

void loop() {
  uint32_t now = millis();
  audioLoop();

  uint8_t b = button();
  if (b == 2) {
    if (setupMode) stopSetup(); else { stopAudio(); flashAll(5); askSetup(); }
  } else if (b == 3 && phase <= P_GAP) {   // next carol
    stopAudio(); medley = songOn = false; phase = P_GAP; phaseStart = now - GAP_MS + 400;
  } else if (b == 1 && !setupMode) {
    mode = (Mode)((mode + 1) % M_COUNT); saveMode();
    stopAudio(); allOff(); for (auto& l : level) l = 0;
    if (mode != M_OFF) flashAll(mode);  // 1, 2, 3 or 4 flashes
    applyMode();
  }

  if (setupMode) {
    server.handleClient();
    if (pendingStop && (int32_t)(now - stopAt) >= 0) stopSetup();
    else if (now - setupLastUse > SETUP_TIMEOUT_MS) stopSetup();
  } else if (mode == M_LIGHT || withSound()) runShow(now);

  audioLoop();
  renderLeds(now);
}
