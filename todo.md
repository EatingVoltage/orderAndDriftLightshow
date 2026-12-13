# TODO — ORDER AND DRIFT LIGHTSHOW

Stand 2026-12-06. Box hängt am **mioXL USB-Host-Port 7 (HST 7)**. Firmware heute: MIDI only
(`USE_AUDIO=0`), Smooth-Show (`SMOOTH_SHOW=1`), Tasten aus (`FITTED_BUTTONS=0`), Start in SHOW.

## Offen

### Minilogue: Noten kommen nicht mehr durch (mioXL-Filter)
- Der Minilogue hat eine eigene MIDI-Clock (≈132 BPM) gesendet. Ableton ist Master, die zweite Clock
  lässt den Puls der Box doppelt zählen und stolpern.
- Nachgewiesen am 06.12. um 16:27:12: Minilogue abgezogen → Clock auf „mioXL All Keys“ sofort weg.
- In Auracle einen Filter auf den Minilogue-Eingang gesetzt. Die Clock ist weg, **aber auch seine
  Noten**. Nord (Kanal 5) kommt normal über All Keys durch, das Problem liegt also nur am Minilogue-Eingang.
- Wahrscheinlich blockt der Filter mehr als nur „Clock“ (oder Haken = durchlassen statt blocken),
  oder der Minilogue wurde nach dem Wiederanstecken nicht erkannt.
- Momentan nicht dringend, Minilogue-Noten werden für die Show gerade nicht gebraucht.
- **Zu tun:** Filter so einstellen, dass nur Clock geblockt wird. Langfristig besser: Clock-Ausgabe am
  Minilogue selbst abschalten (Global → Clock Source / Clock-Tx), falls ihn niemand als Clock braucht.
- Prüfen: Minilogue spielen → Noten auf Kanal 1 über All Keys, keine Clock.

### Strips: Flackern = Übertragung elektrisch gestört (bewiesen 06.12.)
- **Freeze-Test** (`-D FREEZE_TEST`, 2 s Muster, dann keine Daten mehr): **ruhig**. LEDs und Strom im Stand sind ok.
- **Static-Test** (`-D STATIC_TEST`, bit-identisches Bild mit 50 Hz): **flackert**. Die Daten werden auf dem Weg
  Chip → Opfer-LED → Säule verfälscht.
- Code-seitig behoben (hat allein nicht gereicht): ganzzahliger PIO-Teiler (vorher 18,75 → Jitter) und Timing
  T1/T2/T3 = 3/3/4 (vorher war der 0-Puls 250 ns, an der Spec-Grenze). Siehe `strips.h`.
- **A/B mit Adafruit NeoPixel** (`-D STRIP_LIB=1`) statt eigenem PIO+DMA-Treiber: **flackert genauso**. Damit
  ist der Treiber entlastet. Zurück auf `STRIP_LIB=0` (eigener Treiber: parallel, 50 Hz, blockiert die CPU nicht).
- **Nächste Tests:** Box an Powerbank statt Mac (Masseschleife?) · Opfer-LED überbrücken (`LEAD_PIXELS=0`) · Spannung an der Opfer-LED messen (~4,3 V?) ·
  Kabellänge und Führung Daten/GND (verdrillt?).
- **Lösung:** 74AHCT125 statt Opfer-LEDs, Daten und GND verdrillt zu jeder Säule.

### (älter) Strips: wildes Blinken / weiße Zone vom Ende
- Ein Teil war die **Phantom-Taste** (siehe unten). Ist abgestellt, das Flackern bleibt aber.
- Firmware geprüft: Strip-Treiber (PIO/DMA/Timing) ohne Fehler. Die Box startet nicht neu und gibt ein
  stehendes HANG-Muster aus (Statuszeile konstant). Es flackert **auch direkt am Mac**, der mioXL ist es also nicht.
- GND Netzteil ↔ Box ist verbunden, die Opfer-LED ist eingebaut.
- Fehlerbild: Muster ist eine Zeit lang korrekt → **weiße Zone füllt sich vom Ende (oben) her** → wildes
  Flackern in allen Farben, manchmal die ganze Säule. Mit halber Helligkeit (`HANG_BRIGHT=80`) nicht weg.
- Verdacht: Spannung am Ende der Säule bricht ein (LEDs rasten auf Weiß) oder das Netzteil geht in den Schutz.
- **Zu tun:**
  1. Spannung oben am Säulenende messen, während HANG läuft (< 4,5 V = Strom).
  2. Netzteil: Ampere pro Säule, Stecker/Klemmen fest?
  3. Strip-Typ prüfen: WS2812B (RGB) oder SK6812 RGBW? Die Firmware sendet RGB/GRB, 24 Bit.
  4. +5 V/GND zusätzlich oben einspeisen.
  5. Säulen an der Box tauschen: Wandert der Fehler mit der Säule oder bleibt er am Ausgang?

### Tasten B1/B2 (GP5/GP6): Phantom-Drücke
- Die Box hat „beide Tasten 1 s gehalten“ erkannt, ohne dass jemand gedrückt hat. Modus SHOW → HANG → DEMO
  im Kreis, Mood/Palette sprangen.
- 13.12.: wieder eingeschaltet (`FITTED_BUTTONS=1`): B1 = Muster, B2 = Palette. Beide halten wechselt den Modus nicht mehr,
  ein Tipp zählt erst ab 50 ms. Rohzustand steht in der Statuszeile: `btn 00`. Springt Muster/Palette von selbst → Hardware.
- **Zu tun:** Verkabelung prüfen (lange Leitungen neben den Strip-Kabeln? richtiger Pin?), 100 nF von
  jedem Tastenpin nach GND, dann `FITTED_BUTTONS=1`.

### Audioeingang
- Er ist nicht tot: Pegel 0.4–0.7, Kicks wurden erkannt. Die Ruhelage liegt aber bei ~1780 statt 2048
  (Bias verschoben). Heute ignoriert (`USE_AUDIO=0`).

### Clock / Puls
- Die Box zählt Viertel ab dem MIDI-Start. Kommt sie mitten im Song dazu, kann der Puls gegen den Beat
  versetzt sein, bis zum nächsten Start.
- Sicherstellen, dass auf HST 7 nur **eine** Clock ankommt (Ableton über Tempo-Bus).

### Lichtrollen pro Instrument
- Kanäle: 1 Minilogue · 2 ? · 5 Nord Stage · 9 + 12 Gitarre · 15/16 Micro · Osmose ?
- Drums gibt es heute nur auf Kanal 10 (GM). Idee: jedem Instrument eine Rolle geben
  (Nord = Flächen/Farbe, Minilogue = Puls, Gitarre = Funken, Micro = Glitzer). Siehe `midi_reader.h` `drumVoice()`.

### Kleinkram
- **Build im Projektordner geht nicht:** Der Pfad hat Doppel-Leerzeichen und `&`
  (`  Projects/Order & Drift/…`). Ordner umbenennen oder eine Kopie in einem einfachen Pfad bauen.
- **Statuszeile:** Kommazahlen (Pegel, Energy, P1/P2) werden leer ausgegeben, printf ohne Float-Support?
- **USB-LED:** neu = aus ohne MIDI, schwach = Clock, hell = Noten/CC. Die „verbunden“-Anzeige fehlt dadurch.
- Änderungen von heute sind noch nicht committet. CLAUDE.md muss nachgezogen werden
  (`USE_AUDIO`, `SMOOTH_SHOW`, `FITTED_BUTTONS`).
