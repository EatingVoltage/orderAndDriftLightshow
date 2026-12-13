# MIDI-Kanäle – Order & Drift

Stand: 13.12.2026. Alles, was bisher über die Kanäle bekannt ist, an einem Ort.
Leere Felder und „?“ = noch offen, bitte ergänzen.

**Quelle** sagt, woher die Angabe kommt:
- *Angabe* = von Manuel genannt (06.12.2026)
- *gemessen* = am Mac auf „mioXL All Keys“ mitgehört (13.12.2026)
- *Tabelle* = „Rack Connections“ in „260220 Order & Drift Project.xlsx“

## Kanäle

| Kanal | Instrument | mioXL-Port | Quelle | Lightshow (INSTR-Modus) | Notiz |
|---|---|---|---|---|---|
| 1 | Minilogue | USB Host 2 | Angabe, Tabelle | „Minilogue“, Magenta | Eigene Clock (~132 BPM) im mioXL gefiltert; der Filter blockt auch die Noten → offen |
| 2 | **Osmose** (alle MPE-Kanäle zusammengelegt, nur auf dem Weg zur Box) | | eingerichtet 13.12.2026 | „Osmose“, Grün | Vorher „unklar“: prüfen, dass sonst nichts auf Kanal 2 sendet. Die Box liest hier Noten und Pressure |
| 3 | – | | | „ch3?“, Gelb | |
| 4 | – | | | „ch4?“, Blau | |
| 5 | Nord Stage | USB Host 1 | Angabe, Tabelle | „Nord“, Amber | |
| 6 | – | | | „ch6?“, Lime | |
| 7 | – | | | „ch7?“, Rot | |
| 8 | – | | | „ch8?“, Aqua | |
| 9 | Gitarre (MIDI) | | Angabe | „Gitarre“, Warmweiß | |
| 10 | – | | | „Drums“, Weiß | Die Firmware liest Drums nur auf Kanal 10; benannt ist hier nichts |
| 11 | – | | | „ch11?“, Violett | |
| 12 | Gitarre (MIDI) | | Angabe | „Gitarre“, Warmweiß | |
| 13 | – | | | „ch13?“, Orange | |
| 14 | – | | | „ch14?“, Tiefblau | |
| 15 | Micro (MicroFreak?) | USB Host 3 | Angabe, Tabelle | „Micro“, Cyan | **Konflikt:** Osmose am 13.12. hier gemessen (ohne MPE) |
| 16 | Micro (MicroFreak?) | USB Host 3 | Angabe, Tabelle | „Micro“, Cyan | Darum bleiben die ch16-Lichtcues der Box aus (`MIDI_CUES`) |

„–“ = kein Instrument bekannt. Ob der Kanal wirklich frei ist, ist nicht geprüft.

## Ohne festen Kanal

| Gerät | mioXL-Port | Kanal | Notiz |
|---|---|---|---|
| Osmose | USB Host 4, „port 2“ (Tabelle) | 15 gemessen; mit MPE 2–16; zur Box: 2 | Siehe unten |
| DrumBrute | DIN (Tabelle: „DrBrute“), Mac-Port „mioXL DrumBrute“ | ? | |
| Ableton (Clock) | Mac-Port „mioXL Tempo“ (vermutlich) | – | Ableton ist der Clock-Master; andere Clocks an der Quelle abschalten |
| Lightshow-Box | USB Host 7 („HST 7“) | empfängt alle | Bekommt alle Synths + Abletons Clock |

## Osmose und MPE

- **Gemessen am 13.12.2026:** Noten auf Kanal 15, ohne Pitch Bend, Pressure oder CCs, also gerade ohne MPE.
- **Gewünscht:** Die Osmose soll MPE behalten. Mit MPE (untere Zone) ist Kanal 1 der Master, und jede Note wandert über die Kanäle 2–16. Das überschneidet sich mit Nord (5), Gitarre (9, 12) und Micro (15, 16).
- **Getestet:** ein zweiter USB-MIDI-Port an der Box. Der mioXL-Host-Port routet den zweiten Port nicht getrennt. Verworfen.
- **Eingerichtet am 13.12.2026:** Auf dem Weg zur Box legt der mioXL alles von der Osmose auf **Kanal 2**. Ableton bekommt die Osmose weiter mit vollem MPE.
  Die Box liest auf Kanal 2 Noten und Pressure; der stärkste Finger zählt. Pitch Bend liest sie nicht.
  Noch zu prüfen: an der Box im INSTR-Modus spielen. Alles grün = richtig, tiefer drücken = heller.
- **Offen:** In der Tabelle steht unter der Osmose „port 2“. Das Spielen der Tasten kommt normalerweise auf Port 1 der Osmose; in Auracle prüfen.
- **Ableton:** „All Keys“ fasst mehrere Synths zusammen. Kommt die Osmose über „All Keys“ in eine MPE-Spur, behandelt Ableton auch Nord, Gitarre und Micro als MPE-Stimmen. Die Osmose sollte einen eigenen Port zu Ableton haben.
