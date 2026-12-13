# Plan: Die Lightshow zeigt, was wir hören (Schritt 1: nur MIDI)

Stand 13.12.2026. Audio kommt später, als eigener Schritt.

## Warum es heute nicht passt

| Problem | Folge auf dem Licht |
| --- | --- |
| Drums werden nur auf Kanal 10 erkannt, im Set spielt niemand auf Kanal 10 | keine Kick, keine Snare: das Licht schlägt nicht mit |
| Alle anderen Noten sind „Melodie“, egal ob Bass, Fläche oder Lead | ein Nord-Akkord und eine Gitarrennote wirken gleich |
| Smooth-Show: nur 3 ruhige Muster, keine weisse Ebene | selbst richtig erkannte Ereignisse sind kaum sichtbar |
| Alle drei Säulen zeigen dasselbe | keine Instrumente nebeneinander |
| Abschnitte (Break, Build, Drop) sind noch nicht gebaut | kein Bogen über den Song |
| Clock kam doppelt (im mioXL behoben, auf HST 7 noch nicht bestätigt) | Puls doppelt so schnell |
| Die Box zählt Takte ab MIDI-Start | kommt sie mitten im Song dazu, liegt die Eins falsch |

Und: Wir sehen nicht, was die Box versteht. Jede Änderung ist heute ein Versuch auf gut Glück.

## Vorgehen

### 1. Messschleife schliessen

Ohne die kann man nichts gezielt einstellen.

- **Aufnehmen:** Ein Script am Mac nimmt pro Song alles MIDI vom mioXL mit Zeitstempel auf (eine Datei pro Song).
- **Abspielen:** Dasselbe Script spielt eine Aufnahme direkt in die Box (Box am Mac). So kann man ohne Band am Licht arbeiten, immer mit derselben Musik.
- **Rückmeldung der Box:** Die Box schreibt pro Viertel eine Zeile: was sie erkannt hat (Kick, Snare, Bass, Akkord, Lead, Energie, Abschnitt) und was die Show daraus macht (Muster, Palette, Helligkeit). Seriell, wenn sie am Mac hängt; über den mioXL per SysEx, wenn sie an HST 7 hängt.
- **Fertig, wenn:** ein Song aufgenommen ist, in die Box abgespielt werden kann und das Protokoll zeigt, was die Box verstanden hat.

### 2. Wer spielt was: Kanalkarte

Feste Karte statt Raten: Das Setup ist bekannt und ändert sich selten.

| Kanal | Instrument | Rolle (Vorschlag) |
| --- | --- | --- |
| ? | DrumBrute | Drums: Notennummer → Kick / Snare / Hat / Becken |
| 1 | Minilogue | Bass oder Lead (aus der Aufnahme bestimmen) |
| 2 | ? | ? |
| 5 | Nord Stage | Akkorde / Fläche |
| 9, 12 | Gitarre | Lead |
| 15, 16 | Micro | Lead / Arpeggio |
| ? | Osmose | ? |

- Die Karte steht in `config.h` und gilt nur für dieses Setup. Später kann die Box die Rolle aus dem Spiel lernen (Tonlage, Notenlänge, Mehrstimmigkeit).
- Aus den Aufnahmen von Schritt 1 lesen wir ab, was auf welchem Kanal wirklich passiert.
- **Fertig, wenn:** im Protokoll jede Note einer Rolle zugeordnet ist und Kick/Snare auf den Schlag kommen.

### 3. Mehr aus MIDI lesen

`listen::Music` bekommt pro Rolle eigene Felder, gefüllt nur aus MIDI:

- **Drums:** Kick, Snare, Hat, Becken mit Anschlagstärke.
- **Bass:** gerade klingende Note und Lautstärke.
- **Akkord:** gehaltene Noten des Akkordinstruments, Grundton, Dur/Moll, wie lange schon.
- **Lead:** Note, Tonhöhe (0..1), Anschlag, Noten pro Sekunde.
- **Pro Rolle:** aktiv ja/nein, Dichte, Lautstärke.
- **Steuerungen:** Pitchbend, Modulation und gezielte CCs (z. B. Filter) als Ausdruck.
- **Takt:** Song Position Pointer lesen, damit die Eins auch beim Einstieg mitten im Song stimmt.
- **Fertig, wenn:** das Protokoll eines Songs die Rollen sauber trennt.

### 4. Hören → Sehen: die Zuordnung

Eine Tabelle, die wir zusammen festlegen. Vorschlag:

| Was wir hören | Was man sieht |
| --- | --- |
| Kick | ganze Säule pulst kurz heller |
| Snare | Funken über die Säule |
| Hats | feines Glitzern |
| Bass-Note | Leuchten vom Boden, Höhe = Lautstärke |
| Akkord | Grundfarbe; Grundton → Farbton, Moll → kühler, Dur → wärmer; Wechsel blendet über |
| Lead-Note | Lichtpunkt; Höhe auf der Säule = Tonhöhe |
| viel gespielt / wenig | schnelleres / ruhigeres Muster, Musterwahl nach Energie |
| Break (keine Drums) | Drums-Ebene weg, nur Akkordfarbe atmet |
| Drop (Drums kommen zurück) | ein Einsatz auf der Eins |

- **Pro Säule** (Schritt 3 der bisherigen Liste): z. B. Mitte = Drums + Bass, Seiten = Akkord + Lead. Oder alle drei gleich, aber mit diesen Ebenen.
- **Ruhig, aber lesbar:** Die Smooth-Show wird nicht abgeschaltet, sondern bekommt die Ereignis-Ebene gedämpft statt gar nicht.
- **Fertig, wenn:** beim Abspielen einer Aufnahme jemand ohne Hinsehen auf die Instrumente sagen kann, was gerade spielt.

### 5. Abschnitte

- BREAK nach 4+ Takten ohne Kick, BUILD bei steigender Dichte, DROP beim ersten Kick danach auf einer Eins. Ein falscher Drop ist schlimmer als ein verpasster.
- Mit den Aufnahmen testbar: Wo im Song liegt der Drop, erkennt ihn die Box?

### 6. Abnahme im Proberaum

- Pro Song: Aufnahme → Abspielen → einstellen → live gegenprüfen an HST 7.
- Checkliste: Puls auf dem Schlag · Kick sichtbar · Akkordwechsel sichtbar · Lead folgt der Tonhöhe · Break/Drop stimmen · nichts blitzt ohne Grund.

## Später: Audio

Wenn MIDI steht: Line-In für das, was kein MIDI hat (Gesang, akustische Gitarre, Gesamtlautstärke). Pro Stimme gilt MIDI vor Audio, so wie der Reader es heute schon vorsieht. Vorher den verschobenen Ruhepegel (~1780 statt 2048) beheben.

## Offene Fragen

1. Auf welchem Kanal spielt die DrumBrute, und welche Noten sind Kick, Snare, Hats?
2. Was spielen Kanal 2 und der Osmose?
3. Welche Rolle hat der Minilogue: Bass oder Lead?
4. Passt die Zuordnung in Schritt 4, oder soll ein Instrument etwas anderes auslösen?
5. Drei Säulen gleich, oder Instrumente auf verschiedene Säulen?
6. Wie ruhig soll es bleiben: Smooth mit gedämpften Ereignissen, oder in lauten Teilen die volle Show?
