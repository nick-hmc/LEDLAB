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

// Stroombegrenzing: FastLED dimt automatisch als het hierboven komt.
#define LED_VOLTS      5
#define MAX_MILLIAMPS  4000

// ---------- Wifi ----------
// De gegevens van het IoT-netwerk staan in include/secrets.h (niet in git).
// Maak dat bestand door include/secrets.example.h te kopiëren.
// Zonder secrets.h start de ESP32 alleen een eigen hotspot.
#if __has_include("secrets.h")
  #include "secrets.h"
#endif
#ifndef WIFI_SSID
  #define WIFI_SSID    ""
#endif
#ifndef WIFI_PASS
  #define WIFI_PASS    ""
#endif

// Eigen hotspot (als WIFI_SSID leeg is of verbinden mislukt)
#define AP_SSID        "LED-Lab"
#define AP_PASS        "ledlab123"   // minimaal 8 tekens

// Naam op het netwerk: http://ledlab.local
#define HOSTNAME       "ledlab"

// Tijdzone voor de openingstijden (Nederland, met zomertijd)
#define TIMEZONE       "CET-1CEST,M3.5.0,M10.5.0/3"

// Wachtwoord voor draadloos uploaden (moet gelijk zijn aan --auth in platformio.ini)
#define OTA_PASS       "ledlab-ota"
