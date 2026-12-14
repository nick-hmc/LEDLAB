// =====================================================================
//  LedLab - instellingen
//  Pas hier de hardware en wifi aan. De rest van de code hoeft niet te
//  veranderen.
// =====================================================================
#pragma once

// ---------- Ledstrip ----------
#define LED_PIN        5          // datapin: pin "SCK" op de HUZZAH32 = GPIO5
#define LED_TYPE       WS2812B    // WS2812B, SK6812, WS2811, ...
#define COLOR_ORDER    GRB        // GRB voor de meeste WS2812B-strips
#define VIVID_COLORS   1          // 1 = vollere kleuren, dichter bij het voorbeeld op je scherm

// Opbouw van het paneel: kolommen x rijen sleuven
#define GRID_COLS      4
#define GRID_ROWS      9

// Hoeveel leds zitten er achter één sleuf?
#define LEDS_PER_SLOT  1

// Leds die vóór de eerste sleuf zitten (bijv. een stuk kabel/strip dat je
// niet ziet). Meestal 0.
#define LED_OFFSET     0

// Hoe loopt de strip langs de sleuven?
//   COLUMN_MAJOR 1 = strip loopt eerst een hele kolom af (boven->onder),
//                    dan naar de volgende kolom.
//   COLUMN_MAJOR 0 = strip loopt eerst een hele rij af (links->rechts).
//   SERPENTINE   1 = elke volgende kolom/rij loopt de andere kant op (zigzag).
// Twijfel? Kies modus "Test" op de webpagina: de sleuven lichten één voor
// één op in de volgorde van het raster. Klopt het niet, wijzig dit.
#define COLUMN_MAJOR   1
#define SERPENTINE     1

// Hangt het paneel ondersteboven ten opzichte van de strip?
//   1 = alles 180 graden gedraaid (geldt voor alle modi en shows), 0 = normaal.
#define ROTATE_180     1

// Staan letters in de modus Tekst in spiegelbeeld? Zet dit dan op 1.
#define MIRROR_X       0

// Stroombegrenzing: FastLED dimt automatisch als het hierboven komt.
#define LED_VOLTS      5
#define MAX_MILLIAMPS  4000

// ---------- Wifi ----------
// Alle wachtwoorden (IoT-netwerk, hotspot en draadloos uploaden) staan in
// include/secrets.h (niet in git). Maak dat bestand door
// include/secrets.example.h te kopiëren.
// Is WIFI_SSID leeg, dan start de ESP32 alleen een eigen hotspot.
#if __has_include("secrets.h")
  #include "secrets.h"
#else
  #error "include/secrets.h ontbreekt: kopieer include/secrets.example.h en vul hem in"
#endif
#ifndef WIFI_SSID
  #define WIFI_SSID    ""
#endif
#ifndef WIFI_PASS
  #define WIFI_PASS    ""
#endif

// Vast IP-adres op het IoT-netwerk, bijv. voor een QR-code. Staat in secrets.h.
// Leeg = het adres dat het netwerk uitdeelt. Gateway, masker en DNS komen altijd
// van het netwerk zelf.
#ifndef FIXED_IP
  #define FIXED_IP     ""
#endif

// Eigen hotspot (als WIFI_SSID leeg is of verbinden mislukt)
#define AP_SSID        "LED-Lab"

// Naam op het netwerk: http://ledlab.local
#define HOSTNAME       "ledlab"

// Tijdzone voor de openingstijden (Nederland, met zomertijd)
#define TIMEZONE       "CET-1CEST,M3.5.0,M10.5.0/3"

// ---------- Kerst ----------
// De modus "Kerst" bestaat alleen van en met XMAS_FROM tot en met XMAS_TO
// (jjjjmmdd). Hij start dan vanzelf na elke herstart; na afloop komt de vorige
// modus terug.
#define XMAS_FROM      20261214
#define XMAS_TO        20261220

// Reserve als de tijdserver (NTP) geblokkeerd is: de tijd uit het antwoord van
// deze website. Er worden geen gegevens meegestuurd.
#define TIME_HTTP_HOST "www.google.com"

// Controle op de wachtwoorden uit secrets.h
#if !defined(AP_PASS) || !defined(OTA_PASS)
  #error "AP_PASS of OTA_PASS ontbreekt in include/secrets.h (zie secrets.example.h)"
#else
  static_assert(sizeof(AP_PASS) >= 9 && sizeof(AP_PASS) <= 64,
                "Vul AP_PASS in include/secrets.h in (8 tot 63 tekens)");
  static_assert(sizeof(OTA_PASS) >= 9,
                "Vul OTA_PASS in include/secrets.h in (minimaal 8 tekens)");
#endif
