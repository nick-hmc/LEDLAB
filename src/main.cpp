#include <Arduino.h>
// =====================================================================
//  LedLab - interactieve firmware voor de ledopstelling in het lab
//
//  Hardware : Adafruit HUZZAH32 Feather (ESP32) + adresseerbare ledstrip
//  Bediening: webpagina via wifi (telefoon/laptop)
//
//  PlatformIO-project: zie platformio.ini en README.md
//  Instellingen staan in include/config.h, wifi in include/secrets.h
// =====================================================================
#include <FastLED.h>
#include <WiFi.h>
#include <WebServer.h>
#include <DNSServer.h>
#include <ESPmDNS.h>
#include <Preferences.h>
#include <ArduinoOTA.h>
#include <esp_sntp.h>
#include <esp_netif.h>
#include <esp_netif_net_stack.h>
#include <lwip/etharp.h>
#include <lwip/priv/tcpip_priv.h>

#include "config.h"
#include "webpage.h"
#include "font.h"

// ---------------------------------------------------------------------
//  Afgeleide constanten
// ---------------------------------------------------------------------
static const int NUM_SLOTS = GRID_COLS * GRID_ROWS;
static const int NUM_LEDS  = LED_OFFSET + NUM_SLOTS * LEDS_PER_SLOT;

CRGB leds[NUM_LEDS];
CRGB frame[NUM_SLOTS];   // wat elke sleuf toont (index = r * GRID_COLS + c)
CRGB paint[NUM_SLOTS];   // tekening voor modus "Tekenen"

// ---------------------------------------------------------------------
//  Modi
// ---------------------------------------------------------------------
enum Mode : uint8_t {
  M_SOLID = 0, M_BREATHE, M_RAINBOW, M_WAVE, M_TWINKLE,
  M_RAIN, M_FIRE, M_SNAKE, M_PAINT, M_TEST, M_XMAS, M_TEXT, M_COUNT
};
static const char* MODE_NAMES[M_COUNT] = {
  "Vast", "Ademen", "Regenboog", "Golf", "Sterren",
  "Regen", "Vuur", "Slang", "Tekenen", "Test", "Kerst", "Tekst"
};

// ---------------------------------------------------------------------
//  Toestand (wordt bewaard in flash)
// ---------------------------------------------------------------------
struct State {
  uint8_t mode   = M_WAVE;
  uint8_t bri    = 160;     // 0..255
  uint8_t speed  = 50;      // 1..100
  CRGB    color  = CRGB(255, 140, 40);  // warm wit/oranje
  bool    autoCycle = false;
  uint8_t autoMinutes = 5;
} st;

Preferences prefs;
bool     dirty = false;
uint32_t dirtySince = 0;

void markDirty() { dirty = true; dirtySince = millis(); }

// ---------------------------------------------------------------------
//  Indeling: sleuf (kolom, rij) -> index op de strip
// ---------------------------------------------------------------------
int slotChainIndex(int c, int r) {
#if MIRROR_X
  c = GRID_COLS - 1 - c;
#endif
#if ROTATE_180
  c = GRID_COLS - 1 - c;
  r = GRID_ROWS - 1 - r;
#endif
#if COLUMN_MAJOR
  int line = c, pos = r, len = GRID_ROWS;
#else
  int line = r, pos = c, len = GRID_COLS;
#endif
#if SERPENTINE
  if (line & 1) pos = len - 1 - pos;
#endif
  return line * len + pos;
}

int gridIndex(int c, int r) { return r * GRID_COLS + c; }

// Schermkleuren zien er op leds bleek uit: een beetje bijgemengd wit valt daar
// veel meer op. Dit haalt dat wit eruit en verzwakt de mengkleur. De helderheid
// blijft gelijk, en wit en grijs blijven wit en grijs.
CRGB toLedColor(const CRGB& c) {
#if VIVID_COLORS
  float hi = max(c.r, max(c.g, c.b));
  float lo = min(c.r, min(c.g, c.b));
  if (hi == lo) return c;
  float w = lo / hi;
  float white = hi * w * w * w * w;             // bijna weg, behalve bij (bijna) wit
  auto channel = [&](uint8_t x) -> uint8_t {
    float h = (x - lo) / (hi - lo);             // 0 = zwakste, 1 = sterkste kanaal
    h = 0.25f * h + 0.75f * h * h;
    return (uint8_t)(white + (hi - white) * h + 0.5f);
  };
  return CRGB(channel(c.r), channel(c.g), channel(c.b));
#else
  return c;
#endif
}

void pushFrameToStrip() {
  for (int r = 0; r < GRID_ROWS; r++) {
    for (int c = 0; c < GRID_COLS; c++) {
      int start = LED_OFFSET + slotChainIndex(c, r) * LEDS_PER_SLOT;
      CRGB col = toLedColor(frame[gridIndex(c, r)]);
      for (int k = 0; k < LEDS_PER_SLOT; k++) leds[start + k] = col;
    }
  }
  FastLED.setBrightness(st.bri);
  FastLED.show();
}

// ---------------------------------------------------------------------
//  Rimpels: tik op een sleuf -> kring van licht die uitdijt
// ---------------------------------------------------------------------
struct Ripple { float c, r; uint32_t start; uint8_t hue; bool active; };
static const int MAX_RIPPLES = 8;
Ripple ripples[MAX_RIPPLES];

void addRipple(int c, int r) {
  int slot = 0; uint32_t oldest = UINT32_MAX;
  for (int i = 0; i < MAX_RIPPLES; i++) {
    if (!ripples[i].active) { slot = i; break; }
    if (ripples[i].start < oldest) { oldest = ripples[i].start; slot = i; }
  }
  ripples[slot] = { (float)c, (float)r, millis(), (uint8_t)random8(), true };
}

void renderRipples() {
  const uint32_t now = millis();
  const float LIFE = 1800.0f;            // ms
  const float SPEED = 1.0f / 140.0f;     // sleuven per ms
  for (int i = 0; i < MAX_RIPPLES; i++) {
    Ripple& rp = ripples[i];
    if (!rp.active) continue;
    float age = now - rp.start;
    if (age > LIFE) { rp.active = false; continue; }
    float radius = age * SPEED;
    float fade = 1.0f - age / LIFE;
    for (int r = 0; r < GRID_ROWS; r++) {
      for (int c = 0; c < GRID_COLS; c++) {
        float d = sqrtf((c - rp.c) * (c - rp.c) + (r - rp.r) * (r - rp.r));
        float ring = 1.0f - fabsf(d - radius);
        if (ring <= 0) continue;
        uint8_t v = (uint8_t)(255 * ring * fade);
        frame[gridIndex(c, r)] += CHSV(rp.hue, 200, v);
      }
    }
  }
}

// ---------------------------------------------------------------------
//  Animaties
// ---------------------------------------------------------------------
float phase = 0;          // loopt op met snelheid
inline uint8_t ph8(float x) { return (uint8_t)((uint32_t)x); }  // veilig naar 0..255
uint32_t lastFrameMs = 0;

uint8_t twinkle[NUM_SLOTS];
uint8_t twinkleHue[NUM_SLOTS];
float   drop[GRID_COLS];
float   dropSpeed[GRID_COLS];

void renderSolid() {
  fill_solid(frame, NUM_SLOTS, st.color);
}

void renderBreathe() {
  uint8_t v = sin8(ph8(phase * 0.6f));
  v = scale8(v, 220) + 35;  // nooit helemaal uit
  for (int i = 0; i < NUM_SLOTS; i++) { frame[i] = st.color; frame[i].nscale8_video(v); }
}

void renderRainbow() {
  uint8_t base = ph8(phase);
  for (int r = 0; r < GRID_ROWS; r++)
    for (int c = 0; c < GRID_COLS; c++)
      frame[gridIndex(c, r)] = CHSV(base + r * 14 + c * 6, 230, 255);
}

void renderWave() {
  uint8_t base = ph8(phase * 1.5f);
  for (int r = 0; r < GRID_ROWS; r++) {
    for (int c = 0; c < GRID_COLS; c++) {
      uint8_t v = sin8(base - r * 30 - c * 10);
      v = scale8(v, 230) + 25;
      CRGB px = st.color; px.nscale8_video(v);
      frame[gridIndex(c, r)] = px;
    }
  }
}

void renderTwinkle() {
  uint8_t chance = 4 + st.speed / 6;
  for (int i = 0; i < NUM_SLOTS; i++) {
    twinkle[i] = qsub8(twinkle[i], 3 + st.speed / 20);
    if (random8() < chance && twinkle[i] < 20) {
      twinkle[i] = 255;
      twinkleHue[i] = random8(3) == 0 ? random8() : 0;  // soms een kleurtje
    }
    CRGB base = st.color; base.nscale8_video(25);
    CRGB spark = twinkleHue[i] ? CRGB(CHSV(twinkleHue[i], 180, twinkle[i]))
                               : CRGB(st.color).nscale8_video(twinkle[i]);
    frame[i] = base + spark;
  }
}

void renderRain() {
  fadeToBlackBy(frame, NUM_SLOTS, 40 + st.speed);
  float step = 0.02f + st.speed * 0.004f;
  for (int c = 0; c < GRID_COLS; c++) {
    drop[c] += step * dropSpeed[c];
    if (drop[c] > GRID_ROWS + 3) {           // nieuwe druppel
      drop[c] = -random8(0, 6);
      dropSpeed[c] = 0.6f + random8(0, 100) / 100.0f;
    }
    int r = (int)drop[c];
    if (r >= 0 && r < GRID_ROWS) frame[gridIndex(c, r)] = st.color;
  }
}

// Vuur: vloeiende ruis die omhoog stroomt, dus geen losse sprongen per beeld.
// Onderaan heet (goud), naar boven toe via oranje en rood naar donker.
DEFINE_GRADIENT_PALETTE(FIRE_GP) {
    0,   6,   0,  0,
   70, 110,   0,  0,
  130, 230,  25,  0,
  190, 255, 110,  0,
  255, 255, 190, 20
};

void renderFire() {
  static const CRGBPalette16 palette = FIRE_GP;
  static float level[NUM_SLOTS];
  static uint32_t flow = 0, last = millis();
  uint32_t dt = min<uint32_t>(millis() - last, 100);
  last = millis();
  flow += dt * (100 + st.speed * 3);            // 1000 = 1 stap in de ruis
  uint16_t up = flow / 1000, slow = flow / 4000;
  float mix = 1.0f - expf(-(float)dt / 120.0f); // hitte loopt er rustig achteraan

  for (int c = 0; c < GRID_COLS; c++) {
    // elke kolom heeft een vlam die langzaam hoger en lager wordt
    float height = 0.75f + (inoise8(c * 140 + 5000, slow) - 128) / 220.0f;
    for (int r = 0; r < GRID_ROWS; r++) {
      float y = (GRID_ROWS - 1 - r) / (float)(GRID_ROWS - 1);   // 0 onder, 1 boven
      float lick = (inoise8(c * 110, r * 75 + up, slow) - 128) / 128.0f;
      float target = constrain(1.0f - y * 0.75f / height + lick * (0.35f + 0.35f * y), 0.0f, 1.0f);
      float& l = level[gridIndex(c, r)];
      l += (target - l) * mix;
      frame[gridIndex(c, r)] = ColorFromPalette(palette, (uint8_t)(l * 240), 255, LINEARBLEND);
    }
  }
}

void renderSnake() {
  // Slang volgt een zigzagpad door het raster
  fadeToBlackBy(frame, NUM_SLOTS, 60);
  int len = 6;
  int head = ((int)(phase / 8)) % NUM_SLOTS;
  for (int k = 0; k < len; k++) {
    int p = (head - k + NUM_SLOTS) % NUM_SLOTS;
    int r = p / GRID_COLS;
    int c = (r & 1) ? GRID_COLS - 1 - (p % GRID_COLS) : p % GRID_COLS;
    uint8_t v = 255 - k * (255 / len);
    frame[gridIndex(c, r)] = CHSV(ph8(phase / 4) + k * 6, 220, v);
  }
}

void renderPaint() {
  memcpy(frame, paint, sizeof(frame));
}

// --- Tekst -----------------------------------------------------------
// Stijl 0: de letters verschijnen één voor één, midden op het paneel.
// Stijl 1: de tekst schuift van onder naar boven, eerste letter voorop.
static const int MAX_TEXT = 32;
char    text[MAX_TEXT + 1] = "HMC LAB";
uint8_t textStyle = 0;
float   textPos = 0;

// Alleen tekens die in het lettertype zitten; false als er niets overblijft
bool setText(const char* in) {
  char out[MAX_TEXT + 1];
  int n = 0;
  bool any = false;
  for (; *in && n < MAX_TEXT; in++) {
    char ch = toupper((unsigned char)*in);
    if (ch == ' ') { if (n && out[n - 1] != ' ') out[n++] = ch; }
    else if (glyphRows(ch)) { out[n++] = ch; any = true; }
  }
  if (!any) return false;
  if (out[n - 1] == ' ') n--;
  out[n] = 0;
  strcpy(text, out);
  textPos = 0;
  return true;
}

void renderText() {
  static uint32_t last = 0;
  float dt = min<uint32_t>(millis() - last, 100) / 1000.0f;
  last = millis();
  int len = strlen(text);
  const int left = (GRID_COLS - 4) / 2;

  if (textStyle == 0) {
    float secs = 0.25f + 1.6f * powf(1.0f - st.speed / 101.0f, 1.5f);   // per letter
    textPos += dt / secs;
    if (textPos >= len + 1) textPos = 0;           // één tel donker na het woord
    int i = (int)textPos;
    float f = (textPos - i) * secs;                // seconden in deze letter
    const float FADE = 0.1f;
    float v = constrain(min(f, secs - f) / FADE, 0.0f, 1.0f);
    uint32_t rows = i < len ? glyphRows(text[i]) : 0;
    const int top = (GRID_ROWS - GLYPH_ROWS) / 2;
    for (int r = 0; r < GRID_ROWS; r++)
      for (int c = 0; c < GRID_COLS; c++) {
        CRGB px = glyphOn(rows, c - left, r - top) ? st.color : CRGB(CRGB::Black);
        frame[gridIndex(c, r)] = px.nscale8((uint8_t)(v * 255));
      }
    return;
  }

  const int STEP = GLYPH_ROWS + 2;                 // letter plus twee lege rijen
  textPos += dt * (1.5f + st.speed * 0.12f);       // rijen per seconde
  if (textPos >= len * STEP + GRID_ROWS) textPos = 0;
  int whole = (int)textPos;
  float part = textPos - whole;
  auto lit = [&](int c, int y) -> float {          // y = rij in de hele tekst
    if (y < 0 || y >= len * STEP) return 0;
    return glyphOn(glyphRows(text[y / STEP]), c - left, y % STEP);
  };
  for (int r = 0; r < GRID_ROWS; r++)
    for (int c = 0; c < GRID_COLS; c++) {
      int y = r + whole - GRID_ROWS;
      CRGB px = st.color;
      frame[gridIndex(c, r)] = px.nscale8((uint8_t)(255 * (lit(c, y) * (1 - part) + lit(c, y + 1) * part)));
    }
}

void renderTest() {
  // Licht de sleuven één voor één op, rij voor rij van linksboven.
  // Als de indeling in config.h klopt, zie je dat op het paneel ook zo.
  int k = (millis() / 400) % NUM_SLOTS;
  for (int i = 0; i < NUM_SLOTS; i++) frame[i] = CRGB(8, 8, 8);
  frame[0] = CRGB(0, 40, 0);         // linksboven altijd groen
  frame[k] = CRGB::White;
}


// ---------------------------------------------------------------------
//  Openingstijden van het lab
//
//  - Gesloten       : nachtstand (zacht gloeiend, of uit)
//  - 15 min vóór open: de sleuven gaan één voor één aan ("opwarmen")
//  - Open gaat       : zonsopgang-show, daarna de gekozen modus
//  - Elk heel uur    : een regenboogveeg van boven naar beneden
//  - Laatste 30 min  : zandloper die leegloopt (groen -> oranje -> rood)
//  - Sluiten         : zonsondergang-show, daarna nachtstand
//
//  Wie tijdens sluitingstijd iets op de webpagina doet, krijgt de
//  bediening tot de volgende wissel van het rooster ("handmatig").
// ---------------------------------------------------------------------
#include <time.h>
#include <sys/time.h>

struct Slot { uint16_t start, end; };       // minuten na middernacht, start==end = geen
Slot sched[7][2];                           // index = tm_wday (0 = zondag)
bool    schedEnabled = true;
uint8_t nightBri = 0;                       // nachtstand: 0 = helemaal uit
bool    manualOverride = false;

static const char* DAY_SHORT[7] = { "zo", "ma", "di", "wo", "do", "vr", "za" };

void defaultSchedule() {
  memset(sched, 0, sizeof(sched));
  auto hm = [](int h, int m) { return (uint16_t)(h * 60 + m); };
  sched[1][0] = { hm(10, 0), hm(17, 0) };   // maandag
  sched[1][1] = { hm(18, 0), hm(21, 0) };
  sched[2][0] = { hm(8, 30), hm(17, 0) };   // dinsdag
  sched[3][0] = { hm(8, 30), hm(17, 0) };   // woensdag
  sched[4][0] = { hm(9, 30), hm(17, 0) };   // donderdag
  sched[5][0] = { hm(8, 30), hm(17, 0) };   // vrijdag
}

// --- Vakanties -------------------------------------------------------
// Op deze dagen is het lab dicht en blijft het paneel uit. Aan te passen op de
// webpagina. Standaard: HMC Rotterdam 2026-2027 (hmcollege.nl/schoolvakanties).
struct Holiday { int32_t from, to; char name[24]; };   // dagnummers, t/m
static const int MAX_HOLIDAYS = 16;
Holiday holidays[MAX_HOLIDAYS];
int     holidayCount = 0;

int32_t dayNumber(int y, int m, int d) {    // dagen sinds 1 januari 1970
  int32_t yy = y - (m <= 2);
  int32_t doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
  return yy * 365 + yy / 4 - yy / 100 + yy / 400 + doy - 719468;
}

struct tm dayToTm(int32_t day) {
  time_t t = (time_t)day * 86400;
  struct tm out;
  gmtime_r(&t, &out);
  return out;
}

void addHoliday(int32_t from, int32_t to, const char* name) {
  if (holidayCount >= MAX_HOLIDAYS || from <= 0 || to < from) return;
  Holiday& h = holidays[holidayCount++];
  h.from = from; h.to = to;
  size_t n = 0;
  for (const char* p = name; *p && n < sizeof(h.name) - 1; p++) {
    uint8_t ch = *p;                         // geen tekens die JSON of HTML breken
    h.name[n++] = (ch < 32 || strchr("\"\\<>&,;", ch)) ? ' ' : *p;
  }
  // geen half UTF-8-teken achterlaten als de naam is afgekapt
  if (n == sizeof(h.name) - 1) {
    size_t k = n;
    while (k > 0 && ((uint8_t)h.name[k - 1] & 0xC0) == 0x80) k--;
    if (k > 0 && (uint8_t)h.name[k - 1] >= 0xC0) n = k - 1;
  }
  h.name[n] = 0;
}

void defaultHolidays() {
  holidayCount = 0;
  addHoliday(dayNumber(2026, 10, 19), dayNumber(2026, 10, 23), "Herfstvakantie");
  addHoliday(dayNumber(2026, 12, 21), dayNumber(2027, 1, 1),   "Kerstvakantie");
  addHoliday(dayNumber(2027, 2, 22),  dayNumber(2027, 2, 26),  "Voorjaarsvakantie");
  addHoliday(dayNumber(2027, 3, 26),  dayNumber(2027, 3, 26),  "Goede Vrijdag");
  addHoliday(dayNumber(2027, 3, 28),  dayNumber(2027, 3, 29),  "Pasen");
  addHoliday(dayNumber(2027, 4, 26),  dayNumber(2027, 5, 7),   "Meivakantie");
  addHoliday(dayNumber(2027, 5, 16),  dayNumber(2027, 5, 17),  "Pinksteren");
  addHoliday(dayNumber(2027, 7, 12),  dayNumber(2027, 8, 27),  "Zomervakantie");
}

const Holiday* holidayOn(int32_t day) {
  for (int i = 0; i < holidayCount; i++)
    if (day >= holidays[i].from && day <= holidays[i].to) return &holidays[i];
  return nullptr;
}

bool timeValid() { return time(nullptr) > 1700000000; }

enum LabPhase : uint8_t { LAB_UNKNOWN, LAB_CLOSED, LAB_PREOPEN, LAB_OPEN, LAB_LASTCALL };

struct LabStatus {
  LabPhase phase = LAB_UNKNOWN;
  float    secsToClose = 0;      // als open
  float    secsToOpen = 0;       // als gesloten
  int      nextDay = -1;         // tm_wday van volgende opening
  int32_t  today = 0, nextDate = 0;   // dagnummers
  const Holiday* holiday = nullptr;   // vakantie van vandaag
  uint16_t nextStart = 0, closeAt = 0;
};

LabStatus computeStatus() {
  LabStatus ls;
  if (!timeValid()) return ls;
  time_t t = time(nullptr);
  struct tm now;
  localtime_r(&t, &now);
  float m = now.tm_hour * 60 + now.tm_min + now.tm_sec / 60.0f;

  ls.today = dayNumber(now.tm_year + 1900, now.tm_mon + 1, now.tm_mday);
  ls.holiday = holidayOn(ls.today);

  if (!ls.holiday) for (auto& sl : sched[now.tm_wday]) {
    if (sl.start < sl.end && m >= sl.start && m < sl.end) {
      ls.secsToClose = (sl.end - m) * 60;
      ls.closeAt = sl.end;
      ls.phase = ls.secsToClose <= 30 * 60 ? LAB_LASTCALL : LAB_OPEN;
      return ls;
    }
  }
  // Volgende opening zoeken (vandaag later, of de komende maanden)
  for (int d = 0; d < 100; d++) {
    if (holidayOn(ls.today + d)) continue;
    int wd = (now.tm_wday + d) % 7;
    uint16_t best = 0xFFFF;
    for (auto& sl : sched[wd]) {
      if (sl.start >= sl.end) continue;
      if (d == 0 && sl.start <= m) continue;
      if (sl.start < best) best = sl.start;
    }
    if (best != 0xFFFF) {
      ls.nextDay = wd;
      ls.nextDate = ls.today + d;
      ls.nextStart = best;
      ls.secsToOpen = (d * 1440 + best - m) * 60;
      break;
    }
  }
  ls.phase = (ls.nextDay >= 0 && ls.secsToOpen <= 15 * 60) ? LAB_PREOPEN : LAB_CLOSED;
  return ls;
}

String statusText(const LabStatus& ls) {
  char buf[128];
  if (!schedEnabled) return "Rooster staat uit";
  if (ls.phase == LAB_UNKNOWN) return "Tijd nog onbekend";
  if (ls.phase == LAB_OPEN || ls.phase == LAB_LASTCALL) {
    int mins = (int)(ls.secsToClose / 60);
    snprintf(buf, sizeof(buf), "Lab open · sluit om %02d:%02d (nog %du %02dm)",
             ls.closeAt / 60, ls.closeAt % 60, mins / 60, mins % 60);
  } else if (ls.nextDay >= 0) {
    static const char* MONTHS[12] = { "jan", "feb", "mrt", "apr", "mei", "jun",
                                      "jul", "aug", "sep", "okt", "nov", "dec" };
    char date[12] = "";
    if (ls.nextDate - ls.today >= 7) {
      struct tm n = dayToTm(ls.nextDate);
      snprintf(date, sizeof(date), " %d %s", n.tm_mday, MONTHS[n.tm_mon]);
    }
    snprintf(buf, sizeof(buf), "%s · opent %s%s %02d:%02d", ls.holiday ? ls.holiday->name : "Lab gesloten",
             DAY_SHORT[ls.nextDay], date, ls.nextStart / 60, ls.nextStart % 60);
  } else {
    snprintf(buf, sizeof(buf), "Lab gesloten");
  }
  String s(buf);
  if (manualOverride) s += " · handmatig";
  return s;
}

// --- shows ---
enum Show : uint8_t { SHOW_NONE, SHOW_SUNRISE, SHOW_SUNSET };
Show     show = SHOW_NONE;
uint32_t showStart = 0;
static const uint32_t SHOW_MS = 14000;

void startShow(Show s) { show = s; showStart = millis(); }

// Kleur van de "zon": 0 = diep rood, 1 = warm wit
CRGB sunColor(float k) {
  k = constrain(k, 0.0f, 1.0f);
  if (k < 0.5f) return blend(CRGB(120, 5, 0), CRGB(255, 90, 10), (uint8_t)(k * 2 * 255));
  return blend(CRGB(255, 90, 10), CRGB(255, 200, 120), (uint8_t)((k - 0.5f) * 2 * 255));
}

bool renderShow() {
  if (show == SHOW_NONE) return false;
  float t = (millis() - showStart) / (float)SHOW_MS;
  if (t >= 1.0f) { show = SHOW_NONE; return false; }

  for (int r = 0; r < GRID_ROWS; r++) {
    float fromBottom = (GRID_ROWS - 1 - r) / (float)(GRID_ROWS - 1);  // 0 onder, 1 boven
    for (int c = 0; c < GRID_COLS; c++) {
      float lvl;
      CRGB col;
      if (show == SHOW_SUNRISE) {
        // licht kruipt van onder naar boven, kleur wordt warmer/witter
        lvl = constrain(t * 1.6f - fromBottom * 0.6f, 0.0f, 1.0f);
        col = sunColor(t * 1.2f - fromBottom * 0.3f);
        if (t > 0.8f) {   // afsluiten met een regenboogveeg
          float k = (t - 0.8f) / 0.2f;
          uint8_t amt = sin8(ph8(k * 256) - 64);   // 0 -> 255 -> 0
          col = blend(col, CRGB(CHSV(r * 25 + c * 8 + ph8(k * 255), 220, 255)), amt);
        }
      } else {
        // zon zakt: bovenste rijen doven eerst, kleur wordt rood
        lvl = constrain((1.0f - t) * 1.6f - (1.0f - fromBottom) * 0.6f, 0.0f, 1.0f);
        col = sunColor(1.0f - t * 1.2f + fromBottom * 0.2f);
      }
      col.nscale8_video((uint8_t)(lvl * 255));
      frame[gridIndex(c, r)] = col;
    }
  }
  return true;
}

void renderNight() {
  // zacht ademend gloeien in de basiskleur, op nachtniveau
  uint8_t b = scale8(sin8(ph8(millis() / 40.0f)), 90) + 165;  // 165..255
  for (int i = 0; i < NUM_SLOTS; i++) {
    CRGB px = st.color;
    px.nscale8_video(scale8(nightBri, b));
    frame[i] = px;
  }
}

void renderPreOpen(const LabStatus& ls) {
  // 15 minuten vóór opening gaan de sleuven één voor één aan (van onder)
  renderNight();
  float k = 1.0f - ls.secsToOpen / (15 * 60.0f);
  int lit = (int)(k * NUM_SLOTS);
  for (int n = 0; n < lit && n < NUM_SLOTS; n++) {
    int r = GRID_ROWS - 1 - n / GRID_COLS;
    int c = n % GRID_COLS;
    frame[gridIndex(c, r)] = CRGB(255, 120, 30).nscale8_video(140);
  }
}

void renderHourglass(const LabStatus& ls) {
  // Laatste 30 minuten: het aantal brandende sleuven = resterende tijd.
  // Het "zand" loopt van boven weg; onderaan blijft het langst branden.
  float k = constrain(ls.secsToClose / (30 * 60.0f), 0.0f, 1.0f);
  float litF = k * NUM_SLOTS;
  uint8_t hue = (uint8_t)(k * 96);          // 96 = groen, 0 = rood
  bool lastMinutes = ls.secsToClose < 5 * 60;
  uint8_t pulse = lastMinutes ? sin8(ph8(millis() / 4.0f)) / 2 + 128 : 255;
  for (int n = 0; n < NUM_SLOTS; n++) {
    int r = GRID_ROWS - 1 - n / GRID_COLS;   // vullen vanaf onder
    int c = n % GRID_COLS;
    float lvl = constrain(litF - n, 0.0f, 1.0f);    // laatste sleuf dooft geleidelijk
    CRGB px = CHSV(hue, 230, 255);
    px.nscale8_video((uint8_t)(lvl * pulse));
    if (lvl <= 0) px = CRGB(6, 2, 0);
    frame[gridIndex(c, r)] = px;
  }
}

// Elk heel uur tijdens openingstijd: regenboogveeg van boven naar beneden
int lastChimeHour = -1;
uint32_t chimeStart = 0;

void renderChime() {
  if (!chimeStart) return;
  float t = (millis() - chimeStart) / 2500.0f;
  if (t >= 1.0f) { chimeStart = 0; return; }
  float row = t * (GRID_ROWS + 2) - 1;
  for (int r = 0; r < GRID_ROWS; r++) {
    float d = fabsf(r - row);
    if (d > 1.5f) continue;
    uint8_t v = (uint8_t)(255 * (1.0f - d / 1.5f));
    for (int c = 0; c < GRID_COLS; c++) frame[gridIndex(c, r)] += CHSV(r * 28 + c * 10, 200, v);
  }
}

LabPhase lastPhase = LAB_UNKNOWN;

// Geeft true als het rooster het beeld bepaalt (dan geen gewone modus)
bool renderSchedule() {
  if (!schedEnabled) return false;
  LabStatus ls = computeStatus();
  if (ls.phase == LAB_UNKNOWN) return false;

  bool wasOpen = lastPhase == LAB_OPEN || lastPhase == LAB_LASTCALL;
  bool isOpen  = ls.phase == LAB_OPEN || ls.phase == LAB_LASTCALL;
  if (lastPhase != LAB_UNKNOWN && wasOpen != isOpen) {
    startShow(isOpen ? SHOW_SUNRISE : SHOW_SUNSET);
    manualOverride = false;
  }
  lastPhase = ls.phase;

  // In een vakantie duurt het lang tot de volgende wissel: handbediening
  // vervalt daarom om middernacht.
  static int32_t lastDay = 0;
  if (ls.today != lastDay) {
    if (lastDay && ls.holiday) manualOverride = false;
    lastDay = ls.today;
  }

  if (isOpen) {
    time_t t = time(nullptr);
    struct tm now;
    localtime_r(&t, &now);
    if (now.tm_min == 0 && now.tm_hour != lastChimeHour) {
      lastChimeHour = now.tm_hour;
      chimeStart = millis();
    }
  }

  if (manualOverride) return false;
  switch (ls.phase) {
    case LAB_CLOSED:
      if (ls.holiday) fill_solid(frame, NUM_SLOTS, CRGB::Black);   // vakantie: uit
      else renderNight();
      return true;
    case LAB_PREOPEN:  renderPreOpen(ls);    return true;
    case LAB_LASTCALL: renderHourglass(ls);  return true;
    default:           return false;          // open: gewone modus
  }
}

bool labClosedNow() {
  if (!schedEnabled) return false;
  LabPhase p = computeStatus().phase;
  return p == LAB_CLOSED || p == LAB_PREOPEN;
}

// ---------------------------------------------------------------------
//  Kerst (alleen van XMAS_FROM tot en met XMAS_TO)
// ---------------------------------------------------------------------
bool xmasActive() {
  static uint32_t checked = 0;
  static bool active = false;
  if (checked && millis() - checked < 1000) return active;
  checked = millis() | 1;
  if (!timeValid()) return active = false;
  time_t t = time(nullptr);
  struct tm now;
  localtime_r(&t, &now);
  long day = (now.tm_year + 1900) * 10000L + (now.tm_mon + 1) * 100 + now.tm_mday;
  return active = day >= XMAS_FROM && day <= XMAS_TO;
}

// Start Kerst vanzelf na elke herstart (zodra de tijd bekend is), en zet na
// afloop de vorige modus terug. Wie zelf een andere modus kiest, houdt die tot
// de volgende herstart.
void handleXmas() {
  if (!timeValid()) return;
  if (xmasActive()) {
    static bool checked = false;
    if (checked) return;
    checked = true;
    if (st.mode == M_XMAS) return;
    prefs.putUChar("xmasPrev", st.mode);
    st.mode = M_XMAS;
    markDirty();
  } else if (st.mode == M_XMAS) {
    st.mode = prefs.getUChar("xmasPrev", M_WAVE);
    if (st.mode >= M_COUNT || st.mode == M_XMAS || st.mode == M_TEST) st.mode = M_WAVE;
    markDirty();
  }
}

// Kerstlampjes: rood, groen en goud, met af en toe een witte fonkeling
void xmasLights(CRGB* out) {
  static const CRGB COL[3] = { CRGB(255, 0, 0), CRGB(0, 255, 0), CRGB(255, 190, 0) };
  for (int r = 0; r < GRID_ROWS; r++) {
    for (int c = 0; c < GRID_COLS; c++) {
      int i = gridIndex(c, r);
      CRGB px = COL[(r + c * 2) % 3];
      px.nscale8_video(50 + scale8(sin8(ph8(phase * 0.5f) + i * 83), 205));
      if (sin8(ph8(phase * 0.3f) + i * 151) > 250) px = CRGB::White;
      out[i] = px;
    }
  }
}

// Sneeuw: witte vlokken vallen over nachtblauw, onderaan ligt sneeuw
void xmasSnow(CRGB* out) {
  const float span = GRID_ROWS + 3;
  for (int r = 0; r < GRID_ROWS; r++) {
    for (int c = 0; c < GRID_COLS; c++) {
      float v = r == GRID_ROWS - 1 ? 0.45f : 0.0f;
      for (int k = 0; k < 2; k++) {
        float y = fmodf(phase * (0.010f + 0.002f * ((c * 3 + k) % 4)) + c * 4.7f + k * span / 2, span) - 1;
        v = max(v, 1.0f - fabsf(r - y));
      }
      out[gridIndex(c, r)] = blend(CRGB(0, 0, 40), CRGB::White, (uint8_t)(v * 255));
    }
  }
}

// Zuurstok: schuine rood-witte banen die omhoog draaien
void xmasCandy(CRGB* out) {
  uint8_t base = ph8(phase * 0.5f);
  for (int r = 0; r < GRID_ROWS; r++)
    for (int c = 0; c < GRID_COLS; c++) {
      uint8_t w = sin8(base + r * 43 + c * 43);
      uint8_t k = w < 96 ? 0 : w > 160 ? 255 : (w - 96) * 4 - (w == 160);
      out[gridIndex(c, r)] = blend(CRGB(255, 0, 0), CRGB(200, 200, 200), k);
    }
}

void renderXmas() {
  static void (*const SCENES[])(CRGB*) = { xmasLights, xmasSnow, xmasCandy };
  const uint32_t SCENE_MS = 20000, FADE_MS = 1500;
  uint32_t n = millis() / SCENE_MS, t = millis() % SCENE_MS;
  SCENES[n % 3](frame);
  if (t < FADE_MS) {                       // rustig overvloeien
    CRGB prev[NUM_SLOTS];
    SCENES[(n + 2) % 3](prev);
    for (int i = 0; i < NUM_SLOTS; i++) frame[i] = blend(prev[i], frame[i], (uint8_t)(t * 255 / FADE_MS));
  }
}

void renderFrame() {
  uint32_t now = millis();
  uint32_t dt = now - lastFrameMs;
  lastFrameMs = now;
  phase += dt * (0.02f + st.speed * 0.004f);
  if (phase > 1.0e6f) phase = 0;

  bool showing = renderShow();
  bool scheduled = !showing && st.mode != M_TEST && renderSchedule();
  if (!showing && !scheduled) switch (st.mode) {
    case M_SOLID:   renderSolid();   break;
    case M_BREATHE: renderBreathe(); break;
    case M_RAINBOW: renderRainbow(); break;
    case M_WAVE:    renderWave();    break;
    case M_TWINKLE: renderTwinkle(); break;
    case M_RAIN:    renderRain();    break;
    case M_FIRE:    renderFire();    break;
    case M_SNAKE:   renderSnake();   break;
    case M_PAINT:   renderPaint();   break;
    case M_TEST:    renderTest();    break;
    case M_TEXT:    renderText();    break;
    case M_XMAS:    if (xmasActive()) renderXmas(); else renderWave(); break;
  }
  if (st.mode != M_TEST && !showing) { renderChime(); renderRipples(); }
  pushFrameToStrip();
}

// ---------------------------------------------------------------------
//  Automatisch wisselen van modus
// ---------------------------------------------------------------------
uint32_t lastAutoSwitch = 0;
const uint8_t AUTO_MODES[] = { M_WAVE, M_RAINBOW, M_TWINKLE, M_RAIN, M_FIRE, M_BREATHE, M_SNAKE, M_XMAS };

void handleAutoCycle() {
  if (!st.autoCycle) return;
  if (millis() - lastAutoSwitch < (uint32_t)st.autoMinutes * 60000UL) return;
  lastAutoSwitch = millis();
  int n = sizeof(AUTO_MODES);
  int cur = 0;
  for (int i = 0; i < n; i++) if (AUTO_MODES[i] == st.mode) cur = i;
  st.mode = AUTO_MODES[(cur + 1) % n];
  if (st.mode == M_XMAS && !xmasActive()) st.mode = AUTO_MODES[0];
}

// ---------------------------------------------------------------------
//  Opslaan / laden
// ---------------------------------------------------------------------
void saveState() {
  prefs.putUChar("mode", st.mode);
  prefs.putUChar("bri", st.bri);
  prefs.putUChar("speed", st.speed);
  prefs.putUInt("color", ((uint32_t)st.color.r << 16) | (st.color.g << 8) | st.color.b);
  prefs.putBool("auto", st.autoCycle);
  prefs.putUChar("autoMin", st.autoMinutes);
  prefs.putBytes("paint", paint, sizeof(paint));
  prefs.putBytes("sched", sched, sizeof(sched));
  prefs.putBool("schedEn", schedEnabled);
  prefs.putUChar("nightBri", nightBri);
  prefs.putBytes("hol", holidays, sizeof(holidays));
  prefs.putUChar("holN", holidayCount);
  prefs.putString("text", text);
  prefs.putUChar("textStyle", textStyle);
  dirty = false;
}

void loadState() {
  st.mode  = prefs.getUChar("mode", st.mode);
  if (st.mode >= M_COUNT || st.mode == M_TEST) st.mode = M_WAVE;
  st.bri   = prefs.getUChar("bri", st.bri);
  st.speed = constrain(prefs.getUChar("speed", st.speed), 1, 100);
  uint32_t col = prefs.getUInt("color", 0xFF8C28);
  st.color = CRGB((col >> 16) & 0xFF, (col >> 8) & 0xFF, col & 0xFF);
  st.autoCycle   = prefs.getBool("auto", false);
  st.autoMinutes = constrain(prefs.getUChar("autoMin", 5), 1, 60);
  if (prefs.getBytesLength("paint") == sizeof(paint)) prefs.getBytes("paint", paint, sizeof(paint));
  defaultSchedule();
  if (prefs.getBytesLength("sched") == sizeof(sched)) prefs.getBytes("sched", sched, sizeof(sched));
  schedEnabled = prefs.getBool("schedEn", true);
  nightBri = prefs.getUChar("nightBri", nightBri);
  setText(prefs.getString("text", text).c_str());
  textStyle = prefs.getUChar("textStyle", 0) ? 1 : 0;
  defaultHolidays();
  if (prefs.getBytesLength("hol") == sizeof(holidays)) {
    prefs.getBytes("hol", holidays, sizeof(holidays));
    holidayCount = min<int>(prefs.getUChar("holN", 0), MAX_HOLIDAYS);
  }
}

// ---------------------------------------------------------------------
//  Webserver
// ---------------------------------------------------------------------
WebServer server(80);
DNSServer dns;
bool apMode = false;

bool parseHex(const String& s, CRGB& out) {
  String h = s;
  if (h.startsWith("#")) h = h.substring(1);
  if (h.length() != 6) return false;
  char* end;
  uint32_t v = strtoul(h.c_str(), &end, 16);
  if (*end != 0) return false;
  out = CRGB((v >> 16) & 0xFF, (v >> 8) & 0xFF, v & 0xFF);
  return true;
}

String hex(const CRGB& c) {
  char buf[8];
  snprintf(buf, sizeof(buf), "#%02x%02x%02x", c.r, c.g, c.b);
  return String(buf);
}

void sendState() {
  String j;
  j.reserve(2800);
  j += "{\"mode\":"; j += st.mode;
  j += ",\"bri\":";  j += st.bri;
  j += ",\"speed\":"; j += st.speed;
  j += ",\"color\":\""; j += hex(st.color); j += "\"";
  j += ",\"auto\":"; j += st.autoCycle ? "true" : "false";
  j += ",\"autoMin\":"; j += st.autoMinutes;
  j += ",\"xmas\":"; j += xmasActive() ? "true" : "false";
  j += ",\"cols\":"; j += GRID_COLS;
  j += ",\"rows\":"; j += GRID_ROWS;
  j += ",\"sched\":"; j += schedEnabled ? "true" : "false";
  j += ",\"override\":"; j += manualOverride ? "true" : "false";
  j += ",\"nightBri\":"; j += nightBri;
  j += ",\"status\":\""; j += statusText(computeStatus()); j += "\"";
  j += ",\"clock\":\"";
  if (timeValid()) {
    time_t t = time(nullptr); struct tm now; localtime_r(&t, &now);
    char b[24]; snprintf(b, sizeof(b), "%s %02d:%02d", DAY_SHORT[now.tm_wday], now.tm_hour, now.tm_min);
    j += b;
  }
  j += "\"";
  j += ",\"week\":[";   // per dag (0 = zondag): start1,eind1,start2,eind2 in minuten
  for (int d = 0; d < 7; d++) {
    if (d) j += ",";
    j += "["; j += sched[d][0].start; j += ","; j += sched[d][0].end; j += ",";
    j += sched[d][1].start; j += ","; j += sched[d][1].end; j += "]";
  }
  j += "]";
  j += ",\"text\":\""; j += text; j += "\"";   // alleen veilige tekens, zie setText
  j += ",\"textStyle\":"; j += textStyle;
  j += ",\"holidays\":[";
  for (int i = 0; i < holidayCount; i++) {
    struct tm a = dayToTm(holidays[i].from), b = dayToTm(holidays[i].to);
    char h[96];
    snprintf(h, sizeof(h), "%s[\"%04d-%02d-%02d\",\"%04d-%02d-%02d\",\"", i ? "," : "",
             a.tm_year + 1900, a.tm_mon + 1, a.tm_mday, b.tm_year + 1900, b.tm_mon + 1, b.tm_mday);
    j += h; j += holidays[i].name; j += "\"]";
  }
  j += "]";
  j += ",\"modes\":[";
  for (int i = 0; i < M_COUNT; i++) { if (i) j += ","; j += "\""; j += MODE_NAMES[i]; j += "\""; }
  j += "]}";
  server.send(200, "application/json", j);
}

void sendFrame() {
  // Compact: één string met 6 hex-tekens per sleuf
  String s;
  s.reserve(NUM_SLOTS * 6 + 40);
  s += "{\"mode\":"; s += st.mode; s += ",\"f\":\"";
  char buf[7];
  for (int i = 0; i < NUM_SLOTS; i++) {
    snprintf(buf, sizeof(buf), "%02x%02x%02x", frame[i].r, frame[i].g, frame[i].b);
    s += buf;
  }
  s += "\"}";
  server.send(200, "application/json", s);
}

bool cellArg(int& idx) {
  if (!server.hasArg("i")) return false;
  idx = server.arg("i").toInt();
  return idx >= 0 && idx < NUM_SLOTS;
}

void setupRoutes() {
  server.on("/", HTTP_GET, []() {
    server.sendHeader("Cache-Control", "no-cache");
    server.send_P(200, "text/html", INDEX_HTML);
  });

  server.on("/api/state", HTTP_GET, sendState);
  server.on("/api/frame", HTTP_GET, sendFrame);

  server.on("/api/set", HTTP_POST, []() {
    if (server.hasArg("mode")) {
      int m = server.arg("mode").toInt();
      if (m >= 0 && m < M_COUNT && (m != M_XMAS || xmasActive())) {
        if (m == M_XMAS && st.mode != M_XMAS) prefs.putUChar("xmasPrev", st.mode);
        st.mode = m; lastAutoSwitch = millis();
        if (labClosedNow()) manualOverride = true;   // bediening tot volgende roosterwissel
      }
    }
    if (server.hasArg("bri"))   st.bri   = constrain(server.arg("bri").toInt(), 0, 255);
    if (server.hasArg("speed")) st.speed = constrain(server.arg("speed").toInt(), 1, 100);
    if (server.hasArg("color")) parseHex(server.arg("color"), st.color);
    if (server.hasArg("auto"))  { st.autoCycle = server.arg("auto") == "1"; lastAutoSwitch = millis(); }
    if (server.hasArg("autoMin")) st.autoMinutes = constrain(server.arg("autoMin").toInt(), 1, 60);
    markDirty();
    sendState();
  });

  // Tik op een sleuf: in "Tekenen" kleuren, anders een rimpel
  server.on("/api/tap", HTTP_POST, []() {
    int i;
    if (!cellArg(i)) { server.send(400, "text/plain", "bad cell"); return; }
    int c = i % GRID_COLS, r = i / GRID_COLS;
    if (st.mode == M_PAINT) {
      CRGB col = st.color;
      if (server.hasArg("color")) parseHex(server.arg("color"), col);
      paint[i] = col;
      markDirty();
    } else {
      addRipple(c, r);
    }
    if (labClosedNow()) manualOverride = true;
    server.send(204);
  });

  server.on("/api/fill", HTTP_POST, []() {
    CRGB col = st.color;
    if (server.hasArg("color")) parseHex(server.arg("color"), col);
    fill_solid(paint, NUM_SLOTS, col);
    st.mode = M_PAINT;
    markDirty();
    server.send(204);
  });

  // Tekst tonen: t = tekst, s = stijl (0 letter voor letter, 1 schuiven)
  server.on("/api/text", HTTP_POST, []() {
    if (server.hasArg("t") && !setText(server.arg("t").c_str())) {
      server.send(400, "text/plain", "Geen leesbare tekens");
      return;
    }
    if (server.hasArg("s")) { textStyle = server.arg("s") == "1" ? 1 : 0; textPos = 0; }
    st.mode = M_TEXT;
    lastAutoSwitch = millis();
    if (labClosedNow()) manualOverride = true;
    markDirty();
    sendState();
  });

  server.on("/api/clear", HTTP_POST, []() {
    fill_solid(paint, NUM_SLOTS, CRGB::Black);
    st.mode = M_PAINT;
    markDirty();
    server.send(204);
  });

  // Openingstijden opslaan. w = 28 getallen (7 dagen x start1,eind1,start2,eind2)
  server.on("/api/schedule", HTTP_POST, []() {
    if (server.hasArg("en"))    schedEnabled = server.arg("en") == "1";
    if (server.hasArg("night")) nightBri = constrain(server.arg("night").toInt(), 0, 255);
    if (server.hasArg("resume")) manualOverride = false;
    if (server.hasArg("w")) {
      String w = server.arg("w");
      uint16_t v[28]; int n = 0, from = 0;
      while (n < 28 && from <= (int)w.length()) {
        int comma = w.indexOf(',', from);
        if (comma < 0) comma = w.length();
        v[n++] = constrain(w.substring(from, comma).toInt(), 0, 1440);
        from = comma + 1;
      }
      if (n == 28) {
        for (int d = 0; d < 7; d++)
          for (int k = 0; k < 2; k++) sched[d][k] = { v[d * 4 + k * 2], v[d * 4 + k * 2 + 1] };
      }
      manualOverride = false;
    }
    markDirty();
    sendState();
  });

  // Vakanties opslaan. h = regels "jjjj-mm-dd,jjjj-mm-dd,naam", gescheiden door ;
  server.on("/api/holidays", HTTP_POST, []() {
    if (!server.hasArg("h")) { server.send(400, "text/plain", "h ontbreekt"); return; }
    String all = server.arg("h");
    holidayCount = 0;
    int from = 0;
    while (from < (int)all.length()) {
      int end = all.indexOf(';', from);
      if (end < 0) end = all.length();
      String one = all.substring(from, end);
      int y1, m1, d1, y2, m2, d2, used = 0;
      if (sscanf(one.c_str(), "%d-%d-%d,%d-%d-%d,%n", &y1, &m1, &d1, &y2, &m2, &d2, &used) == 6 && used > 0 &&
          y1 > 2000 && y1 < 2100 && y2 > 2000 && y2 < 2100 &&
          m1 >= 1 && m1 <= 12 && m2 >= 1 && m2 <= 12 && d1 >= 1 && d1 <= 31 && d2 >= 1 && d2 <= 31)
        addHoliday(dayNumber(y1, m1, d1), dayNumber(y2, m2, d2), one.c_str() + used);
      from = end + 1;
    }
    markDirty();
    sendState();
  });

  // Show alvast bekijken
  server.on("/api/show", HTTP_POST, []() {
    startShow(server.arg("type") == "close" ? SHOW_SUNSET : SHOW_SUNRISE);
    server.send(204);
  });

  // Tijd van de telefoon overnemen (handig in hotspot-modus zonder internet)
  server.on("/api/time", HTTP_POST, []() {
    if (server.hasArg("t") && (apMode || !timeValid())) {
      struct timeval tv = { (time_t)strtoul(server.arg("t").c_str(), nullptr, 10), 0 };
      settimeofday(&tv, nullptr);
    }
    sendState();
  });

  // Captive portal: elke onbekende URL -> startpagina
  server.onNotFound([]() {
    if (apMode) {
      server.sendHeader("Location", String("http://") + WiFi.softAPIP().toString() + "/", true);
      server.send(302, "text/plain", "");
    } else {
      server.send(404, "text/plain", "Niet gevonden");
    }
  });
}

// ---------------------------------------------------------------------
//  Wifi
// ---------------------------------------------------------------------

// --- Vast IP-adres (FIXED_IP) ----------------------------------------
// Het netwerk deelt zelf adressen uit (DHCP). Krijgen we een ander adres dan
// FIXED_IP, dan nemen we FIXED_IP zelf, maar alleen als niemand anders het
// gebruikt en het netwerk het accepteert. Anders houden we het DHCP-adres.
struct ArpCall { struct tcpip_api_call_data call; struct netif* nif; ip4_addr_t ip; bool clear; bool found; };

static err_t arpSend(struct tcpip_api_call_data* p) {
  ArpCall* a = (ArpCall*)p;
  if (a->clear) etharp_cleanup_netif(a->nif);
  return etharp_request(a->nif, &a->ip);
}
static err_t arpLookup(struct tcpip_api_call_data* p) {
  ArpCall* a = (ArpCall*)p;
  struct eth_addr* mac; const ip4_addr_t* found;
  a->found = etharp_find_addr(a->nif, &a->ip, &mac, &found) >= 0;
  return ERR_OK;
}

// Antwoordt er een apparaat op dit adres?
bool arpAnswers(IPAddress ip) {
  esp_netif_t* sta = esp_netif_get_handle_from_ifkey("WIFI_STA_DEF");
  if (!sta) return false;
  ArpCall a = {};
  a.nif = (struct netif*)esp_netif_get_netif_impl(sta);
  a.ip.addr = (uint32_t)ip;
  for (int i = 0; i < 4; i++) {
    a.clear = (i == 0);
    tcpip_api_call(arpSend, &a.call);
    delay(300);
    tcpip_api_call(arpLookup, &a.call);
    if (a.found) return true;
  }
  return false;
}

void claimFixedIp() {
  IPAddress want;
  if (strlen(FIXED_IP) == 0) return;
  if (!want.fromString(FIXED_IP)) { Serial.println("FIXED_IP is geen geldig adres"); return; }

  IPAddress ip = WiFi.localIP(), gw = WiFi.gatewayIP(), mask = WiFi.subnetMask();
  IPAddress dns1 = WiFi.dnsIP(0), dns2 = WiFi.dnsIP(1);
  Serial.printf("Via DHCP: %s, gateway %s, masker %s\n", ip.toString().c_str(),
                gw.toString().c_str(), mask.toString().c_str());
  if (ip == want) return;                       // netwerk geeft het al: zo laten
  if (((uint32_t)ip & (uint32_t)mask) != ((uint32_t)want & (uint32_t)mask)) {
    Serial.printf("Vast adres %s past niet in dit netwerk\n", FIXED_IP);
    return;
  }
  if (arpAnswers(want)) {
    Serial.printf("Vast adres %s is al in gebruik\n", FIXED_IP);
    return;
  }
  WiFi.config(want, gw, mask, dns1, dns2);
  delay(200);
  if (WiFi.localIP() == want && arpAnswers(gw)) {
    Serial.printf("Vast adres %s ingesteld\n", FIXED_IP);
    return;
  }
  Serial.println("Netwerk accepteert het vaste adres niet, terug naar DHCP");
  WiFi.config(INADDR_NONE, INADDR_NONE, INADDR_NONE);
  uint32_t t0 = millis();
  while (((uint32_t)WiFi.localIP() == 0 || WiFi.localIP() == want) && millis() - t0 < 10000) delay(100);
}

void startWifi() {
  WiFi.setHostname(HOSTNAME);
  bool connected = false;

  if (strlen(WIFI_SSID) > 0) {
    WiFi.mode(WIFI_STA);
    WiFi.begin(WIFI_SSID, WIFI_PASS);
    Serial.printf("Verbinden met %s", WIFI_SSID);
    uint32_t t0 = millis();
    while (WiFi.status() != WL_CONNECTED && millis() - t0 < 15000) {
      // laat ondertussen een blauw looplichtje zien
      fill_solid(frame, NUM_SLOTS, CRGB::Black);
      frame[(millis() / 150) % NUM_SLOTS] = CRGB::Blue;
      pushFrameToStrip();
      delay(50);
      Serial.print(".");
    }
    connected = WiFi.status() == WL_CONNECTED;
    Serial.println();
  }

  if (connected) {
    claimFixedIp();
    Serial.printf("Verbonden! Open http://%s of http://%s.local\n",
                  WiFi.localIP().toString().c_str(), HOSTNAME);
  } else {
    apMode = true;
    WiFi.mode(WIFI_AP);
    WiFi.softAP(AP_SSID, AP_PASS);
    dns.start(53, "*", WiFi.softAPIP());
    Serial.printf("Hotspot \"%s\" (wachtwoord %s). Open http://%s\n",
                  AP_SSID, AP_PASS, WiFi.softAPIP().toString().c_str());
  }
  WiFi.setSleep(false);   // snellere reactie op de webpagina

  // Tijd via internet (alleen op het IoT-netwerk). Tijdzone Nederland incl. zomertijd.
  configTzTime(TIMEZONE, "pool.ntp.org", "time.google.com");
  if (MDNS.begin(HOSTNAME)) MDNS.addService("http", "tcp", 80);

  // Draadloos uploaden vanuit PlatformIO (env huzzah32_ota)
  ArduinoOTA.setHostname(HOSTNAME);
  ArduinoOTA.setPassword(OTA_PASS);
  ArduinoOTA.setMdnsEnabled(false);   // mDNS draait hierboven al
  ArduinoOTA.onStart([]() { FastLED.clear(true); });
  ArduinoOTA.begin();
}

// --- Tijd via een website --------------------------------------------
// Sommige netwerken blokkeren NTP. Elke website stuurt ook de tijd mee (de
// Date-regel). Dit draait in een eigen taak, zodat de animaties doorlopen.
volatile bool ntpOk = false;

time_t httpTime() {
  WiFiClient http;
  if (!http.connect(TIME_HTTP_HOST, 80, 4000)) return 0;
  http.setTimeout(4);
  http.print("HEAD /generate_204 HTTP/1.1\r\nHost: " TIME_HTTP_HOST "\r\nConnection: close\r\n\r\n");
  time_t result = 0;
  for (int i = 0; i < 40; i++) {
    String line = http.readStringUntil('\n');
    line.trim();
    if (line.length() == 0) break;
    if (!line.substring(0, 5).equalsIgnoreCase("Date:")) continue;
    int d, y, h, m, s; char mon[4];           // Date: Mon, 14 Dec 2026 16:15:56 GMT
    if (sscanf(line.c_str() + 5, " %*3s, %d %3s %d %d:%d:%d", &d, mon, &y, &h, &m, &s) != 6) break;
    const char* names = "JanFebMarAprMayJunJulAugSepOctNovDec";
    const char* p = strstr(names, mon);
    if (!p) break;
    int mo = (p - names) / 3 + 1;
    result = (time_t)dayNumber(y, mo, d) * 86400 + h * 3600 + m * 60 + s;
    break;
  }
  http.stop();
  return result > 1700000000 ? result : 0;
}

void timeTask(void*) {
  for (;;) {
    delay(10000);                             // NTP krijgt eerst de kans
    if (ntpOk) break;
    if (WiFi.status() != WL_CONNECTED) continue;
    time_t t = httpTime();
    if (!t) { Serial.println("Tijd ophalen via website mislukt"); delay(50000); continue; }
    if (!ntpOk) {
      struct timeval tv = { t, 0 };
      settimeofday(&tv, nullptr);
      Serial.println("Tijd opgehaald via website");
    }
    delay(6UL * 3600 * 1000);                 // klok bijstellen, 4x per dag
  }
  vTaskDelete(nullptr);
}

// --- Wifi herstellen --------------------------------------------------
// Draait in de loop zonder te wachten, zodat de animaties doorlopen.
//  - Hotspot-modus: zoek elke minuut opnieuw het IoT-netwerk, behalve als er
//    iemand met de hotspot verbonden is. Gelukt? Dan gaat de hotspot uit.
//  - Verbinding weggevallen: probeer elke halve minuut opnieuw.
void handleWifi() {
  static const uint32_t RETRY_AP_MS = 60000, RETRY_STA_MS = 30000, TRY_MS = 15000;
  static uint32_t last = millis();
  static bool trying = false, wasLost = false;
  if (strlen(WIFI_SSID) == 0) return;
  bool online = WiFi.status() == WL_CONNECTED;

  if (apMode) {
    if (trying && online) {
      trying = false;
      apMode = false;
      dns.stop();
      WiFi.softAPdisconnect(true);
      WiFi.mode(WIFI_STA);
      WiFi.setSleep(false);
      claimFixedIp();
      configTzTime(TIMEZONE, "pool.ntp.org", "time.google.com");
      Serial.printf("Wifi gevonden, hotspot uit. Open http://%s\n", WiFi.localIP().toString().c_str());
    } else if (trying && millis() - last > TRY_MS) {
      trying = false;                  // niet gelukt, alleen de hotspot houden
      last = millis();
      WiFi.disconnect();
      WiFi.mode(WIFI_AP);
    } else if (!trying && millis() - last > RETRY_AP_MS) {
      last = millis();
      if (WiFi.softAPgetStationNum() > 0) return;
      trying = true;
      Serial.println("IoT-netwerk opnieuw zoeken");
      WiFi.mode(WIFI_AP_STA);
      WiFi.begin(WIFI_SSID, WIFI_PASS);
    }
    return;
  }

  if (!online) {
    if (!wasLost) { wasLost = true; last = millis(); Serial.println("Wifi weggevallen"); }
    else if (millis() - last > RETRY_STA_MS) {
      last = millis();
      Serial.println("Opnieuw verbinden");
      WiFi.reconnect();
    }
  } else if (wasLost) {
    wasLost = false;
    claimFixedIp();
    Serial.printf("Weer verbonden. Open http://%s\n", WiFi.localIP().toString().c_str());
  }
}

// ---------------------------------------------------------------------
//  Setup & loop
// ---------------------------------------------------------------------
void setup() {
  Serial.begin(115200);
  delay(200);
  Serial.println("\nLedLab start");

  FastLED.addLeds<LED_TYPE, LED_PIN, COLOR_ORDER>(leds, NUM_LEDS).setCorrection(TypicalLEDStrip);
  FastLED.setMaxPowerInVoltsAndMilliamps(LED_VOLTS, MAX_MILLIAMPS);
  FastLED.clear(true);

  prefs.begin("ledlab", false);
  loadState();

  for (int c = 0; c < GRID_COLS; c++) { drop[c] = -random8(0, 8); dropSpeed[c] = 1.0f; }

  sntp_set_time_sync_notification_cb([](struct timeval*) { ntpOk = true; });
  startWifi();
  xTaskCreate(timeTask, "tijd", 6144, nullptr, 1, nullptr);
  setupRoutes();
  server.begin();
  lastFrameMs = millis();
  lastAutoSwitch = millis();
}

void loop() {
  if (apMode) dns.processNextRequest();
  handleWifi();
  ArduinoOTA.handle();
  server.handleClient();

  static uint32_t lastRender = 0;
  if (millis() - lastRender >= 16) {       // ~60 fps
    lastRender = millis();
    handleXmas();
    handleAutoCycle();
    renderFrame();
  }

  // Bewaar instellingen een paar seconden na de laatste wijziging
  if (dirty && millis() - dirtySince > 3000) saveState();
}
