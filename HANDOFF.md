# HANDOFF – HEULSUSE

**Status (21.12.2026, 3. Fassung):** Testversion auf Branch `test/first-sound`, PR #1 mit Labels `test` + `hold`
(nur Windows). 1. Fassung (Wellenleiter-Modelle, Bandrauschen, Radio außerhalb des Tonumfangs, Verstimmung je Taste) klang
beim Spielen schrecklich: Rauschen, jede Taste anders. 2. Fassung (additiv,
5 Stimmen) klang in allen Presets gleich und knackte bei Akkorden mit 6–8 Tönen. 3. Fassung: pro Preset berechnete
Bandstreifen (`dsp/Tapes.h`), jedes der 19 Presets nach genau einem Klangbeispiel (Reihenfolge = Beispiel 1–16, 18–20;
Körperkurve per `tools/fit/fit.py` angepasst), 12 Stimmen, Sättigung je Stimme, weicher Begrenzer. Schwächste Treffer:
Snow Bells, Frozen Zither, Closing Time, Drunk Mandolin. MIDI Learn auf allen Reglern (Rechtsklick).

**Klangregeln (verbindlich):** kein Rauschen, kein Radio, kein Zufall je Taste; jede Taste gestimmt, gleich laut wie die
Nachbarn, jedes Mal gleich. Klangziel: modernes, futuristisches Mellotron, extrem traurig, fett, juicy, ein Teppich,
harmonisch ineinander. Die Klangbeispiele sind die Referenz (liegen NICHT im Repo).
Klangfarbe der 19 Beispiele, Median je Oktavband (dB): 45 Hz -22 | 90 -6 | 180 -5 | 355 -7 | 710 -16 | 1400 -28 | 2800 -54.
Gelernt: Verbreiterung (Chorus, verstimmte Spieler, Hall auf beiden Seiten gleich) nie auf den Grundton legen, sonst
schwimmt die Lautstärke von Taste zu Taste. `hs_engine_test` prüft das jetzt für jede Taste in jedem Preset.

**Design (21.12.2026, gewählt): Regenfenster.** Nachtblauer Klavierlack, beschlagene Scheibe, Presetname mit dem Finger
geschrieben (Klick links/rechts = zurück/vor, Rechtsklick = Liste), jede Note lässt einen Tropfen laufen (tief links, hoch
rechts), Spuren beschlagen wieder. Kein Keyboard auf dem Panel. Bilder in `res/` kommen aus Blender: `tools/design/`
(`pip install bpy`; rain.py -> window.py = Scheibe, `scene.py A_parts <ordner>/ 100 56` = Panel, Knöpfe in 8 Drehphasen,
Fader; danach pack.py = nach res/. lower.png = untere Panelhälfte, wird auf panel.png = ganzes Panel gelegt; Pfade oben in den Skripten anpassen, Schriften Jost/Reenie Beanie aus @fontsource).
Regler: gedrehtes Aluminium (kreisförmiger Schliff, polierte Fase, feine Rändelung, gefräste Kerbe); die ersten
schwarzen Kappen mit weichen Rillen wirkten „geschmolzen“ und sind raus. Metall braucht eigene Lichter (light linking).
`hs_render out.png [scale] [preset] [sekunden]` rendert und prüft das Panel (Überlappung, Fenstergröße, Kosten, Tropfen).

**Eigene Namen, vier neue Regler (21.12.2026, spät):** nichts heißt mehr wie beim Original (die Tabelle unten beschreibt das
Original). sink = darkness, wobble = context, arrive = waiting, stay = linger, closer = looming, octave = altitude,
mood = paradigm, pulse = omen. Die vier Filterregler sind raus, dafür reverb (Kathedrale, oben Oktav-Schimmer), chorus
(6 Stimmen, Bass bleibt stehen), dst (je Taste eigene Verzerrung mit Unteroktave, Höhen gedämpft: nie schrill), drown (rückwärts + eine
Oktave tiefer, nur Oktaven = immer harmonisch). `hs_engine_test` misst jeden Regler über den ganzen Weg in jedem Preset.
Neue Wörter aufs Panel: `ONLY_PANEL=1 python3 scene.py A_parts parts/ 100 56`, dann pack.py (Regler-Bilder bleiben).

**Stand 22.12.2026, Engine 2 (Version 2.0):** statt fester Obertöne simulierte Spieler (Einsatz, Anschleifen, spätes Vibrato,
Kraft), Hände (Hammer, Zupfen, Glocken), Körper mit Resonanzen, Vokale; Stereo; Velocity. 12 Instrumente statt 19, alte Projekte
über `presetOf10`. Neues Instrument = ein Block in `Presets.h` + eine Zeile in `Curves.inc`, danach `hs_engine_test`.
DEEP (Schalter, ab Werk an, `Engine::tidy`): tiefe Akkorde aufräumen – nur der tiefste Ton behält Bass, gedrängte Töne unter C3
übernimmt der Spieler eine Oktave höher, reine Stimmung über dem Basston, Bass mono; ab C4 unverändert.
Knirschen (22.12.): kam von Obertönen im Gleichtakt (Impulse), Chor/Orchester eine Oktave tiefer, Lautstärke-Regelung, die tiefen Wellen folgte,
und Sprüngen in DEEP. Test `crackles` in hs_engine_test (über 3 kHz, 14 dB über der Umgebung) fängt das jetzt ab.
**Offen:** Rückmeldungen.
GAIN / VOL (rechts neben dem Fenster, seit 2.2): GAIN (seit 2.3) = `Hot`: Bandsättigung am Ausgang hinter der weichen Regelung; Bassanhebung direkt,
erzeugte Obertöne nur bis 1 kHz (sonst knirschen tiefe Akkorde), Pegel leicht zurück (sonst schlägt der Bass am Hörschutz an); VOL = Mitte wie bisher, darüber weich begrenzt, darunter hinter der Regelung. Fenster 1136 statt 1296 breit.
Nur das Panel neu (Regler-Bilder bleiben): `ONLY_PANEL=1 NO_ROW=panel python3 scene.py A_parts parts3/ 100 64`. Alles:
Blender: `NO_ROW=1 python3 scene.py A_parts parts3/ 100 64` (Panel, side0-7 = gain/vol), dann pack.py.
The Tape Runs Out: kommt ein Akkord, während das Band stoppt, klingt der alte auf seinem langsamen Band aus (`Voice::slow`), Test im hs_engine_test.
MOOD: Klick = nächstes Instrument; halten und eine Taste spielen = C bis H sind die 12 Instrumente, in jeder Oktave.

HEULSUSE ist ein melancholischer Sample-Synth *in the spirit of* FRAKnoise Melancholytron (Allard Krijger, Superbooth 2025/2026, 825 € mit Tastatur / 625 € Desktop „No-Keybed Construct“).

## Original – Fakten

- Buch (72 Seiten, Geschichten/Gedichte/Illustrationen) + Synth. Das Buch ist zugleich das Handbuch; Kapitel 8 ordnet Melancholie-Arten, die Presets folgen dieser Ordnung.
- 25 Tasten ohne Velocity und ohne Aftertouch; MIDI-Out sendet feste Velocity 111.
- 5 Stimmen („one handful“). Ab der 6. Note wird die älteste abgeschnitten.
- Ca. 300 Presets. Pro Taste ein eigenes Sample (3–16 s), mind. 25 pro Preset, oft mehr Oktaven.
- Mono, 16 Bit / 44,1 kHz, Mono-Ausgang. Alles tape-gefärbt, lo-fi/no-fi, oft leicht verstimmt.
- One-Shots wie beim Mellotron: klingen beim Halten aus.
- Außerhalb des Sample-Bereichs: Fax-/Radiosuchlauf-Störgeräusche, an den Rändern mit Noten gemischt. (In HEULSUSE bewusst weggelassen.)
- Starkes Pitchbend → Tape-Stop-Effekt.
- MIDI In, MIDI Thru (als Out konfigurierbar), Mono-Klinke, DC 9–15 V. Regler senden CCs.
- Schwächen: kein Speichern von Presets/Reglerständen, leiser Ausgang mit 50-Hz-Brummen, keine Pedal-Eingänge.

## Bedienelemente (Original-Namen übernehmen, kleingeschrieben wie auf dem Panel)

| Element | Funktion |
|---|---|
| looming (Fader) | Lautstärke für Swells, **invers**: zum Spieler ziehen = lauter |
| altitude ◀ ▶ | Oktave runter/hoch, beide zusammen = Reset |
| darkness | Pitch runter bis −3 Oktaven, stufenlos, ohne Markierung |
| context | Tape-Anlauf: wie lange der Ton braucht, bis er auf Tempo/Tonhöhe ist; Pitch-Instabilität; Pitch-Hüllkurve (wirkt teils mit linger zusammen) |
| waiting | Attack |
| linger | Release; ganz aufgedreht = Sample startet nach dem Ausklingen neu (Loop); bei manchen Presets Tape-Stopp beim Loslassen |
| clouding | Tiefpass |
| stress | Resonanz des Tiefpasses |
| weight | Hochpass |
| focus | Resonanz des Hochpasses |
| paradigm (Taster) | Preset-Seiten aufrufen, dann Preset per Tastenkombi innerhalb einer Oktave wählen (z. B. C# + G) |
| omen (LED) | Status-Leuchte neben paradigm |

## Optik (aus Referenzbildern vom 21.12.2026 – Bilder NICHT ins Repo, Repo ist öffentlich)

- Panel hellgrau/fast weiß, gebürstetes Alu, sichtbare Schrauben in den Ecken und an der Vorderkante.
- Seitenteile aus dunkelbraunem, grob strukturiertem Holz (Original: alte Dielen von Arbeiterhäusern aus Eindhoven).
- Oben links der looming-Fader (schwarze Kappe, senkrechter Schlitz), daneben zwei schwarze Dreieck-Taster (altitude).
- 8 schwarze, kegelförmige, gerippte Drehknöpfe in 2 versetzten Reihen à 4:
  oben darkness · context · waiting · linger, unten clouding · stress · weight · focus.
- Beschriftung: fette Grotesk, klein, schwarz, unter den Bedienelementen.
- Links neben der Tastatur ein Streifen mit gravierten waagerechten Linien, darin omen (kleine Ring-LED, leuchtet bläulich-weiß) und paradigm (runder schwarzer Taster).
- Rechts oben eine Strichgrafik im Bauhaus-/Konstruktivismus-Stil (konzentrische Kreise, großer Kreis, Pfeil im Kreis, Schraffuren) mit dem Schriftzug.
- 25 Tasten (C–C), weiße Tasten hellgrau, schwarze Tasten glänzend, Tastatur in einer Wanne versenkt.
- Buchcover: Bauhaus-Farbflächen (Orange, Violett, Blau, Rot, Rosa, Oliv) mit derselben Strichgrafik.

**Für HEULSUSE:** nah dran, aber nicht zu nah (wie T000R!/DRUMFRUIT). Eigene Strichgrafik und eigener Schriftzug „heulsuse“, kein Melancholytron-Logo. Holz, Alu, Knopfform und die poetischen Namen dürfen bleiben. Abnutzung laut Plugin-Standard (Staub, feine Kratzer, kein Knopf exakt gleich). Bauhaus-Farben aus dem Buch passen gut fürs „?“-Fenster.

## Klang – wichtig

- **Keine Samples von FRAKnoise übernehmen.** Eigene Klänge: selbst erzeugt (Synthese/Physical Modelling) und pro Taste vorgerendert oder live, dann durch eine eigene Tape-Kette (Wow/Flutter, Sättigung, Bandrauschen, leichte Verstimmung).
- Klanggruppen wie im Original: Bass, Glocken/Perkussion, Blech, Zupfer/Gitarre/Mandoline, Orgel, Pianos (auch rückwärts/kaputt), Holzbläser/Reeds, Synths, Streicher, Chöre (leicht verstimmt), Sonstiges (Triller, langsame Tonfolgen) – die Klangnamen auf der Original-Seite sind auch Alltagsdinge (Auto, Ampel, Fabrik, Qualle, Deuren, Raam …).
- Presets nach Arten der Melancholie sortieren (Verlust von jemandem, Verlust von etwas, verlorene Natur …).
- Preset-Konzept laut Plugin-Standard prüfen (Init + SIGNATURE?) – bei einem reinen Preset-Instrument evtl. Ausnahme, noch klären.

## Besser als das Original

- Presets und Reglerstände speichern, kein Brummen, ordentlicher Pegel.
- Optional Stereo-Breite – aber Mono-Charakter als Standard.
- „?“-Fenster als kleines Buch: kurze eigene Texte zu jeder Melancholie-Kategorie.
- Mac-Icon-Kürzel: **HLSS**.

Von Testversion auf Release: Label `test` und `hold` weg, PR auf ready, dann **etwas pushen** (oder Label `mac` ab- und wieder dranmachen). `mac` hängt
schon seit dem Öffnen dran, nochmal setzen löst keinen Build aus, und dann merged nichts (22.12., 2.3).
