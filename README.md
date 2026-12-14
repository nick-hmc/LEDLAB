# LedLab – interactieve firmware voor de ledopstelling

Firmware voor het ledpaneel in het lab: een Adafruit HUZZAH32 Feather (ESP32) met een WS2812B-strip (5V) achter 36 sleuven (4 kolommen × 9 rijen). Je bedient alles via een webpagina op je telefoon.

## Openen in PlatformIO

1. Open de map `LedLab` in VS Code met de PlatformIO-extensie (*PIO Home → Open Project*).
2. Kopieer `include/secrets.example.h` naar `include/secrets.h` en vul in: de naam en het wachtwoord van het IoT-netwerk, een wachtwoord voor de hotspot (`AP_PASS`) en een voor draadloos uploaden (`OTA_PASS`). Vul niets in `secrets.example.h` zelf in: alleen `secrets.h` staat in `.gitignore` en blijft dus uit git.
3. Sluit de Feather aan via USB en kies **Upload** (env `huzzah32`). FastLED wordt automatisch gedownload.
4. Open de **Serial Monitor** (115200 baud). Daar staat het IP-adres.

Daarna is de pagina te openen via `http://ledlab.local` of via het IP-adres.

Lukt het niet om met het IoT-netwerk te verbinden, of is `WIFI_SSID` leeg? Dan start de ESP32 een eigen hotspot **LED-Lab** (met het wachtwoord `AP_PASS`) en opent de pagina vanzelf.

In hotspot-modus zoekt de ESP32 elke minuut opnieuw het IoT-netwerk, zolang niemand met de hotspot verbonden is. Zodra dat lukt, gaat de hotspot uit. Valt de wifi later weg, dan verbindt hij ook vanzelf opnieuw.

### Vast IP-adres

Vul `FIXED_IP` in `include/secrets.h` in om steeds hetzelfde adres te houden, bijvoorbeeld voor een QR-code. Deelt het netwerk een ander adres uit, dan neemt de ESP32 `FIXED_IP` zelf, zolang geen ander apparaat het gebruikt. Is het bezet of weigert het netwerk het, dan houdt hij het uitgedeelde adres; dat staat in de Serial Monitor. Een reservering door de netwerkbeheerder blijft de enige echte garantie.

### Draadloos uploaden

Zit de ESP32 eenmaal op het IoT-netwerk, dan kun je nieuwe versies zonder kabel uploaden:

```
pio run -e huzzah32_ota -t upload
```

Zit je computer op een ander netwerk dan de ESP32, dan werkt de naam `ledlab.local` niet. Gebruik dan het IP-adres uit de Serial Monitor:

```
pio run -e huzzah32_ota -t upload --upload-port <ip-adres>
```

Een gewone **Upload** (zonder env te kiezen) gaat altijd via USB.

Het wachtwoord (`OTA_PASS`) komt uit `include/secrets.h`; PlatformIO leest het daar zelf uit. Verander je het, upload dan één keer via USB, want de ESP32 kent dan nog het oude wachtwoord.

## Wat kan de webpagina?

- **Live voorbeeld van het paneel.** Tik op een vakje en er gaat een rimpeling van licht over het echte paneel.
- **Modi**: Vast, Ademen, Regenboog, Golf, Sterren, Regen, Vuur, Slang, Tekenen en Test.
- **Kerst**: kerstlampjes, sneeuw en een zuurstok, om de 20 seconden iets anders. Deze modus bestaat alleen van 14 tot en met 20 december 2026 (`XMAS_FROM` en `XMAS_TO` in `include/config.h`). In die week start hij vanzelf na elke herstart; na afloop komt de vorige modus terug.
- **Tekst**: typ een woord van maximaal 32 tekens (A-Z, 0-9 en `! ? . - + : ' / *`, waarbij `*` een hartje is). De letters verschijnen één voor één of schuiven omhoog, in de gekozen kleur en snelheid.
- **Tekenen**: veeg over de vakjes om ze in de gekozen kleur te zetten, met een gum, *Alles vullen* en *Wissen*.
- **Kleur, helderheid en snelheid**.
- **Automatisch wisselen** tussen animaties, elke 1 tot 30 minuten.
- Alles wordt bewaard en blijft staan na een herstart.

## Openingstijden van het lab

Het paneel volgt het rooster van het lab (standaard ingesteld):

| Dag | Open |
|---|---|
| Maandag | 10:00–17:00 en 18:00–21:00 |
| Dinsdag, woensdag, vrijdag | 08:30–17:00 |
| Donderdag | 09:30–17:00 |
| Weekend | gesloten |

Wat je ziet:

- **Gesloten**: het paneel is uit. Zet de schuif *Nachtstand* hoger als je het 's nachts zacht wilt laten gloeien.
- **Een kwartier voor opening** gaan de vakjes één voor één aan, van onder naar boven.
- **Bij opening** komt er een zonsopgang van onder naar boven, die eindigt in een regenboog. Daarna speelt de gekozen modus.
- **Elk heel uur** veegt er een regenboog van boven naar beneden.
- **Het laatste halfuur** loopt een zandloper leeg: het aantal brandende vakjes is de tijd die nog over is, en de kleur gaat van groen via oranje naar rood. De laatste 5 minuten knippert hij zacht.
- **Bij sluiting** komt er een zonsondergang en daarna de nachtstand.

**Vakanties.** Tijdens een schoolvakantie is het lab dicht en blijft het paneel helemaal uit. Standaard staan de vakanties van HMC Rotterdam voor 2026-2027 erin ([bron](https://hmcollege.nl/schoolvakanties/)). Je past ze aan op de webpagina onder *Vakanties*. Iemand die het paneel in een vakantie met de hand aanzet, ziet het om middernacht weer uitgaan.

De tijden pas je aan op de webpagina. Met *Opening bekijken* en *Sluiting bekijken* zie je de shows meteen. Als iemand tijdens sluitingstijd iets aanpast, blijft dat staan tot de volgende wissel van het rooster. De knop *Terug naar rooster* zet het meteen terug.

De tijd komt via internet als de ESP32 op het IoT-netwerk zit: via NTP, of via een website als het netwerk NTP blokkeert. In hotspot-modus neemt hij de tijd over van de telefoon die de pagina opent.

## Hardware-instellingen (`include/config.h`)

| Instelling | Standaard | Uitleg |
|---|---|---|
| `LED_PIN` | 5 | Pin **SCK** op de HUZZAH32 |
| `COLOR_ORDER` | GRB | Kleurvolgorde van de strip |
| `VIVID_COLORS` | 1 | Vollere kleuren, dichter bij het voorbeeld op je scherm |
| `LEDS_PER_SLOT` | 1 | Aantal leds achter één sleuf |
| `LED_OFFSET` | 0 | Leds vóór de eerste sleuf |
| `COLUMN_MAJOR` / `SERPENTINE` | 1 / 1 | Hoe de strip langs de sleuven loopt |
| `ROTATE_180` | 1 | Draait het hele beeld 180 graden |
| `MIRROR_X` | 0 | Wisselt links en rechts, als letters in spiegelbeeld staan |
| `MAX_MILLIAMPS` | 4000 | Stroomgrens; FastLED dimt automatisch |

**Klopt de volgorde niet?** Kies de modus **Test**. Dan lichten de vakjes één voor één op, rij voor rij vanaf linksboven (dat vakje is groen). Gaat het op het paneel anders, pas dan `ROTATE_180`, `COLUMN_MAJOR`, `SERPENTINE`, `LEDS_PER_SLOT` of `LED_OFFSET` aan.
