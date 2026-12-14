// Kopieer dit bestand naar include/secrets.h en vul de gegevens in.
// secrets.h staat in .gitignore, zodat het wachtwoord niet in git komt.
#pragma once

#define WIFI_SSID  "naam-van-het-iot-netwerk"
#define WIFI_PASS  "wachtwoord"

// Wachtwoord van de eigen hotspot "LED-Lab" (8 tot 63 tekens)
#define AP_PASS    ""

// Wachtwoord voor draadloos uploaden (minimaal 8 tekens: letters, cijfers, - en _)
#define OTA_PASS   ""

// Vast IP-adres op het IoT-netwerk (leeg = automatisch)
#define FIXED_IP   ""
