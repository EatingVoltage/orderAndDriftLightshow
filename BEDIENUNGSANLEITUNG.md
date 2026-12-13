# Order and Drift Lightshow – Bedienungsanleitung

Stand 13.12.2026

## Was die Firmware macht

Die Firmware macht aus Musik Licht: Sie liest USB-MIDI (und später den Line-Eingang) und spielt damit eine Lichtshow auf drei LED-Säulen. Sie ist für die eigenen Ableton-Live-Sets gebaut und läuft ohne Computer-Software.

| Teil | Was |
| --- | --- |
| Rechner | Waveshare RP2350-Zero |
| Licht | 3 WS2812-Säulen links / Mitte / rechts, je 300 LEDs, Daten kommen am Boden an |
| Eingänge | USB-MIDI (Noten, Clock), Mono-Line-In (Audio), 2 Potis, 2 Taster |
| Anzeigen | 2 Status-LEDs: USB und AUDIO |
| Live-Setup | hängt am mioXL, USB-Host-Port 7 |

Pro Bild (50 pro Sekunde) läuft eine Kette: **hören** (was macht die Musik: Energie, Kick, Snare, Hats, Melodie, Takt) → **Show** (Bewegung und Farbe daraus berechnen) → **Säulen**. Heute zeigen alle drei Säulen dasselbe Bild.

## Die vier Modi

Die Box startet heute in **INSTR** (`START_MODE=3` in platformio.ini), für den Instrumenten-Check. Beim Einschalten füllt sich jede Säule einmal von unten in ihrer Farbe (L rot, M grün, R blau), dann beginnt der Modus.

| Modus | Was man sieht | Wofür |
| --- | --- | --- |
| HANG | jede Säule in ihrer Farbe; jede 10. LED heller, jede 50. weiss; die oberste LED blinkt weiss; ein weisser Punkt steigt alle 3 s vom Boden auf | Säulen aufhängen und verkabeln |
| DEMO | die Show, gespielt von einem eingebauten Song mit 120 BPM (32 Takte: Groove, Break, Build, Drop) | die Show ansehen, ohne etwas anzuschliessen |
| SHOW | die Show, gespielt von USB-MIDI (und dem Line-In, wenn eingeschaltet) | Konzert |
| INSTR | jeder MIDI-Kanal hat eine Farbe; die Säulen zeigen die Mischung der Instrumente, die gerade spielen, und jede Note blitzt in ihrer Farbe auf der Höhe ihrer Tonhöhe | prüfen, welches Instrument was sendet |

**Umschalten:** nur über den seriellen Monitor: `h` (HANG), `d` (DEMO), `s` (SHOW), `i` (INSTR). Die Taster wechseln den Modus nicht mehr, damit Phantom-Drücke die Show nicht in HANG werfen.

**INSTR lesen:**

| Kanal | Instrument | Farbe |
| --- | --- | --- |
| 1 | Minilogue | magenta |
| 5 | Nord | bernstein |
| 9, 12 | Gitarre | warmweiss |
| 10 | Drums | weiss |
| 15, 16 | Micro | cyan |
| 2, 3, 4, 6, 7, 8, 11, 13, 14 | unbekannt | je eine eigene Farbe: grün, gelb, blau, hellgrün, rot, türkis, violett, orange, tiefblau |

- Die Säulen leuchten in der Mischfarbe aller Kanäle, die gerade klingen. Solange Tasten gehalten werden, bleibt das Licht an (Helligkeit = Anschlagstärke); danach blendet es in etwa 1 s aus.
- Jede Note blitzt 0,8 s in der Farbe ihres Kanals auf, tiefe Töne unten, hohe oben.
- Klingt nichts, ist es dunkel bis auf ein schwaches Glimmen der untersten 6 LEDs (zeigt, dass die Box läuft).
- Am seriellen Monitor steht jede Sekunde, welche Kanäle spielen, z. B. `INSTR | ch5 Nord 0.62 held 3 | ch1 Minilogue 0.20 held 0`.

**HANG lesen:**

- Oberste LED bleibt dunkel: Die Säule ist kürzer als 300 LEDs oder vorher unterbrochen.
- Der steigende Punkt hält an: Dort hören die Daten auf.
- Falsche Farbe auf einer Säule: RGB-Streifen statt GRB.
- Rot, Grün, Blau an den falschen Säulen: Stecker vertauscht.

## Bedienung

Im normalen Betrieb wechselt B1 das Muster und B2 die Palette; die Status-LEDs zeigen, was an MIDI und Audio ankommt. Alles andere geht über den seriellen Monitor (`pio device monitor`, 115200 Baud).

### Serielle Befehle

| Taste | Wirkung |
| --- | --- |
| `h` / `d` / `s` / `i` | Modus HANG / DEMO / SHOW / INSTR |
| `m` | nächster Mood (Bewegung) |
| `p` | nächste Palette (Farben) |
| `M` | aktuellen Mood festhalten / wieder freigeben |
| `P` | aktuelle Palette festhalten / wieder freigeben |
| `x` | einen Drop von Hand auslösen (wirkt nicht mit `SMOOTH_SHOW=1`) |
| `a` | Audio-Diagnose ein/aus: 10 Zeilen pro Sekunde mit den Rohwerten des Line-In |

`m` und `p` tun nichts, solange Mood bzw. Palette festgehalten ist.

### Taster

| Aktion | Wirkung |
| --- | --- |
| B1 tippen | nächstes Muster (Mood), Wechsel in 1 s |
| B2 tippen | nächste Palette, Wechsel in 1 s |
| B1 / B2 1 s halten | Muster / Palette festhalten oder wieder freigeben |

Ein Tipp zählt erst ab 50 ms Drücken; kürzere Störimpulse werden ignoriert. Mit `SMOOTH_SHOW=1` wechselt B1 nur zwischen AURORA, BREATHING und CHORD_WAVES, B2 nur zwischen den 7 ruhigen Paletten. Ein festgehaltenes Muster oder eine festgehaltene Palette lässt sich nicht weiterschalten.

### Potis

- **P1 Helligkeit:** 0 bis `MAX_BRIGHT` (heute 255, also voll). Ohne Potis (`FITTED_POTS=0`) fest 120.
- **P2 Empfindlichkeit:** wie leise ein Audiosignal sein darf, damit die Show noch reagiert. Nur mit Line-In wichtig.

### Status-LEDs

Beide LEDs zeigen, was ankommt, auch wenn die Show es nicht benutzt (z. B. Audio bei `USE_AUDIO=0`).

| LED | Aus | Schwach an, blinkt im Takt | Hell aufblitzend |
| --- | --- | --- | --- |
| USB (MIDI) | kein MIDI | MIDI-Clock läuft; kurzes Blinken auf jedem Viertel | Noten oder CCs kommen an |
| AUDIO | kein Signal am Line-In | – | leuchtet mit der Lautstärke |

### Statuszeile

Einmal pro Sekunde schreibt die Box eine Zeile, z. B.:

```
SHOW | audio off ... | midi notes 1234 clock | AURORA / OCEAN* energy 0.42 GROOVE | P1 0.80 P2 0.50 | btn 00 | mA 1200/1180/1210 | ovr 0
```

Darin: Modus, Audio-Pegel und erkannte Kicks/Snares/Hats, Anzahl MIDI-Noten und ob Clock läuft, aktueller Mood / Palette (`*` = festgehalten), Energie und Abschnitt (oder `idle`), Potis, Rohzustand der Taster, geschätzter Strom pro Säule in mA.

## MIDI und Audio

In SHOW hört die Box heute nur auf USB-MIDI (`USE_AUDIO=0`); der Line-In wird ignoriert. Am Computer erscheint sie als USB-MIDI-Gerät „ORDER AND DRIFT LIGHTSHOW“. Ableton schickt ihr alles MIDI ohne Einrichtung.

### Was MIDI bedeutet

| Eingang | Wird zu |
| --- | --- |
| Kanal 10, Noten 35–36 | Kick |
| Kanal 10, Noten 37–41, 43, 45, 47, 48, 50 | Snare (und Toms) |
| Kanal 10, Noten 49, 51–53, 55, 57, 59 | Crash / Becken |
| Kanal 10, alle anderen Noten | Hi-Hat / Percussion |
| alle Noten auf anderen Kanälen | Melodie |
| MIDI-Clock | Schläge, Takte (4/4) und Tempo |
| MIDI-Start | setzt den Taktzähler zurück |

Drums werden also nur auf Kanal 10 erkannt (General-MIDI-Belegung). Aus Noten und Drums macht die Box Pegel für Bass, Mitten und Höhen und eine Gesamtenergie.

**Aktiv oder Leerlauf:** Die Show gilt als aktiv, solange Clock läuft oder in den letzten 6 s eine Note kam.

### Line-In (wenn `USE_AUDIO=1`)

Der Line-In erkennt Kick, Snare und Hi-Hat aus dem Audio und misst Bass, Mitten, Höhen. Wenn MIDI eine Stimme in den letzten 4 s gespielt hat, gilt für diese Stimme MIDI statt Audio. Die Snare-Erkennung (eigenes Band, Rauschboden) kam am 13.12. dazu; mit `a` sieht man die Rohwerte.

### Cues auf Kanal 16 (aus)

Mit dem Build-Schalter `MIDI_CUES` steuern Noten auf Kanal 16 die Show von Hand: 36 Strobe, 37 Blackout, 38 Weiss, 39 Einfrieren (solange gehalten), 48–59 Mood wählen, 60–75 Palette wählen, 47 zurück auf Automatik. Standardmässig aus: Ein Track auf Kanal 16 würde sonst mitten im Song Strobe oder Blackout auslösen.

## Die Show

Die Show wählt selbst, was sie zeigt: einen **Mood** (wie sich das Licht bewegt) und eine **Palette** (welche Farben). Beide wechseln unabhängig und blenden weich ineinander über. Je mehr Energie die Musik hat, desto eher kommen wilde Moods.

- **12 Moods:** CHORD_WAVES, PULSE_BARS, FIRE, AURORA, PARTICLE_FLOW, CHASE, STARS, SPARKS, RAINBOW_ARP, MATRIX, GLITCH, BREATHING.
- **16 Paletten:** EMBER, ICE, TOXIC, NOCTURNE, SUN, NEON, MONO, SPECTRUM, BLOOD, OCEAN, SUNSET, FOREST, CANDY, GOLD, VOID, PLASMA.
- **Die weisse Ebene** liegt über dem Mood: Blitz auf die Kick, Glitzer auf die Hats, Funken auf die Snare, Sternschnuppen bei Melodienoten, Streifen bei Becken, ein weisser Ausbruch beim Drop.
- **Leerlauf:** Nach 6 s ohne Musik driftet die Show in ruhige Farben und Moods.
- Mood-Wechsel passieren bevorzugt an einer Phrasengrenze (alle 8 Takte Clock).

### Smooth-Show (heute eingeschaltet)

Für das erste Live-Setup läuft eine ruhige Version (`SMOOTH_SHOW=1`):

| | Smooth (heute) | Normal |
| --- | --- | --- |
| Moods | nur AURORA, BREATHING, CHORD_WAVES | alle 12 |
| Paletten | EMBER, ICE, NOCTURNE, OCEAN, SUNSET, FOREST, GOLD | alle 16 |
| Überblendung | 6 s automatisch, 1 s per Taste | 1,1 s automatisch, 1 s per Taste |
| Mindestdauer Mood / Palette | 90 s / 120 s | 20 s / 25 s |
| Puls | ein weicher Puls pro Viertel aus der Clock (ohne Clock 120 BPM); MIDI-Drums und Melodienoten heben die Helligkeit kurz an | folgt der Lautstärke und den Schlägen |
| Energie | geglättet über ca. 1 s; mehr Spiel = schnellere Bewegung | reagiert sofort |
| Weisse Ebene, Drop | aus | an |

## Einstellen, Flashen, Fehlersuche

Einstellungen ändert man in `platformio.ini` (Zeilen `-D …` unter `build_flags`) und flasht danach neu.

### Build-Schalter

| Schalter | Heute | Bedeutung |
| --- | --- | --- |
| `START_MODE` | 3 | Startmodus: 0 HANG, 1 DEMO, 2 SHOW, 3 INSTR |
| `SMOOTH_SHOW` | 1 | ruhige Show (siehe oben); 0 = volle Show |
| `USE_AUDIO` | 0 | 0 = nur MIDI; 1 = Line-In + MIDI |
| `FITTED_BUTTONS` | 1 | 1 = B1 Muster, B2 Palette; 0 = Taster ignoriert |
| `FITTED_POTS` | 1 | 0 = keine Potis: Helligkeit fest 120 |
| `MAX_BRIGHT` | 255 | Helligkeitsobergrenze 0–255 (255 = voll) |
| `STRING_BUDGET_MA` | 5000 | Stromgrenze pro Säule in mA; auf das setzen, was das Netzteil pro Säule liefert |
| `LEDS_PER_STRING` | 300 | LEDs pro Säule |
| `LEAD_PIXELS` | 1 | 1 = eine Opfer-LED in der Box vor jeder Säule (statt 74AHCT125) |
| `MIDI_CUES` | aus | Kanal-16-Cues |
| `LIGHTSHOW_MOOD` / `LIGHTSHOW_PALETTE` | aus | einen Mood / eine Palette fest einstellen (zum Testen) |
| `STRIP_LIB` | 0 | 1 = Adafruit-NeoPixel-Treiber zum Vergleich (dann `FRAME_HZ=30`) |
| `FREEZE_TEST` / `STATIC_TEST` | aus | Diagnose für Flackern in HANG |

### Flashen

1. Den Projektordner in einen Pfad ohne Leerzeichen und `&` kopieren (`platformio.ini` und `src/`). Im Originalordner schlägt der Build fehl.
2. Dort `pio run -t upload` ausführen.
3. Mit `pio device monitor` die Statuszeile ansehen und Befehle tippen.

### Fehlersuche

| Problem | Prüfen |
| --- | --- |
| Säulen flackern | in HANG mit `FREEZE_TEST` (ruhig = LEDs ok) und `STATIC_TEST` (flackert = Datenleitung gestört); Lösung: 74AHCT125, Daten und GND verdrillt |
| Puls stolpert oder zählt doppelt | zweite MIDI-Clock im Setup (z. B. Minilogue); nur Ableton darf Clock senden |
| Keine Reaktion auf Drums | Drums müssen auf Kanal 10 kommen |
| Muster oder Palette springt von selbst | Phantom-Tasterdrücke: 100 nF von GP5/GP6 nach GND, Tasterkabel weg von den Strip-Kabeln; notfalls `FITTED_BUTTONS=0` |
| USB-LED bleibt aus | MIDI kommt nicht an; Port am mioXL (HST 7) und Routing prüfen |

Offene Punkte stehen in [todo.md](todo.md).
