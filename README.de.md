# ED Webradio

**Deutsch** | [English](README.md)

Internetradio im Cockpit-Look von **Elite Dangerous** – gebaut als Begleiter für
[ED Overlay Board](https://github.com/Reddisch/ED-Overlay-Board): Das Fenster wird ins VR gespiegelt
und lässt sich dort mit Controller oder Handtracking bedienen.

> **Hinweis:** Dieses Programm wurde mit Hilfe von KI (Claude von Anthropic) erstellt.

<p align="center">
  <img src="docs/screenshots/radio-de.png" alt="Desktop-Fenster mit Hutton Orbital Radio" width="420">
  &nbsp;
  <img src="docs/screenshots/vr-window-de.png" alt="Vereinfachtes VR-Fenster" width="370">
</p>
<p align="center"><sub>Desktop-Fenster (links) und das vereinfachte VR-Fenster fürs Cockpit (rechts)</sub></p>

**[⬇ Neueste Version herunterladen](https://github.com/Reddisch/ED-Webradio/releases/latest)** – entpacken,
`EDWebradio.exe` starten, fertig.

## Funktionen

- **Sender abspielen:** MP3, AAC und HLS-Streams sowie `.pls`/`.m3u`-Playlists. Wiedergabe über die
  Windows-Medienwiedergabe, keine zusätzlichen Codecs nötig
- **Titelanzeige** (ICY-Metadaten: „Interpret – Titel“), lange Titel laufen als Lauftext
- **Sendersuche** in der freien Datenbank [radio-browser.info](https://www.radio-browser.info) (über 50.000 Sender),
  nach Name oder Genre, mit einem Klick reinhören und mit **+** merken
- **Senderliste:** sortieren, umbenennen, entfernen, eigene Stream-URLs hinzufügen.
  Vorbelegt mit u. a. *Hutton Orbital Radio* (ED-Community-Radio) und den Space-/Ambient-Sendern von SomaFM
- **Automatisches Neuverbinden**, wenn ein Stream abbricht
- **Signalanzeige**, segmentierte Lautstärke-Leiste, Stummschalten
- **HUD-Farbe** frei wählbar (wie die HUD-Farbe im Spiel), **Anzeigegröße** 60–250 %
- **Globale Tastenkürzel** (funktionieren, während Elite den Fokus hat), **Medientasten** der Tastatur und das
  Windows-Medien-Overlay
- **Raumklang** (Kopfhörer, neu in 1.1.0 Beta): Das Radio klingt von einer Stelle im Cockpit statt mitten im Kopf,
  in VR auch aus einem 3D-Radio, das man frei hinstellt (siehe [Lautsprecher in VR](#lautsprecher-in-vr))
- **Player-Modus**: Fernbedienung für YouTube Music (Browser oder App), Spotify und jedes andere Programm, das
  Windows als Medienwiedergabe kennt – Titel, Interpret, Cover, Fortschritt, Play/Pause, vor/zurück,
  Lautstärke des Programms und Absenken
- **Joystick im VR**: VR-Fenster ansehen, mit dem Coolie-Hat die Markierung bewegen, mit dem Trigger drücken
  (jede Taste / Achse belegbar); schaut man weg, gehört der Joystick wieder dem Spiel
- **Fernsteuerung per Kommandozeile** – z. B. für VoiceAttack, EDCoPilot, Stream Deck oder HOTAS-Software
- Deutsch / Englisch, galaktisches Datum (3312) und UTC-Zeit wie im Spiel
- Eine einzige `.exe`, keine Installation nötig

<table>
  <tr>
    <td align="center"><img src="docs/screenshots/search-de.png" alt="Sendersuche nach Genre" width="270"><br><sub>Sendersuche nach Name oder Genre</sub></td>
    <td align="center"><img src="docs/screenshots/options-de.png" alt="Optionen: Sprache und HUD-Farbe" width="270"><br><sub>Optionen: Sprache, HUD-Farbe …</sub></td>
    <td align="center"><img src="docs/screenshots/hud-cyan-de.png" alt="Dasselbe Fenster in Cyan" width="270"><br><sub>… in jeder beliebigen HUD-Farbe</sub></td>
  </tr>
</table>

## Mit ED Overlay Board verwenden

Das Programm hat **zwei Fenster**:

- **Desktop-Fenster** – alles: Suche, Senderliste bearbeiten, Optionen.
- **VR-Fenster** („ED Webradio VR“) – nur das Nötigste, groß und gut lesbar: Status, Sender und Titel
  (zweizeilig statt Lauftext), Zurück / Abspielen-Stopp / Weiter, Lautstärke mit großen − / + Knöpfen, Stumm und die
  Senderliste zum Antippen. Es hat keine Taskleisten-Schaltfläche und kann hinter dem Spiel liegen.

So kommt das VR-Fenster ins Cockpit:

1. `EDWebradio.exe` starten (das VR-Fenster öffnet sich daneben; ein-/ausschalten unter *Optionen → VR-Fenster*).
2. In ED Overlay Board ein Fenster vom Typ **window** anlegen: Programm **EDWebradio.exe** und
   Titel enthält **Webradio VR** (sonst könnte das Board das Desktop-Fenster erwischen).
   Direkt in der `config.json` des Overlay Boards:

   ```json
   { "name": "Radio", "type": "window", "processName": "EDWebradio.exe", "titleContains": "Webradio VR",
     "position": [0.45, -0.25, -0.55], "rotation": [-25, -30, 0], "width": 0.28 }
   ```
3. Optional im Overlay Board eine Taste für `toggleWindow` mit `"window": "Radio"` belegen.

Die Schrift im VR-Fenster richtet sich nach seiner Breite: Ein größeres Fenster ist im VR **schärfer**, die Aufteilung
bleibt gleich. Die Textgröße lässt sich zusätzlich unter *Optionen → VR-Fenster* einstellen; dort holt **ZEIGEN** das
Fenster auf dem Desktop nach vorne (zum Verschieben an der Kopfzeile oder zum Ändern der Größe am Rand).

Im VR: Trigger bzw. Pinch klickt, Wischen oder Stick scrollt die Senderliste, auf der Lautstärke-Leiste tippen oder
scrollen ändert die Lautstärke.

**Wichtig:** Die Fenster dürfen hinter dem Spiel liegen, aber nicht minimiert sein. Der Knopf **_** im
Desktop-Fenster (und ein Klick auf das Taskleistensymbol) schiebt es deshalb nur in den Hintergrund.

## Radio leiser, wenn gesprochen wird

Unter *Optionen → Absenken bei Sprache* (Stufe einstellbar, Standard **30 %** der eingestellten Lautstärke):

- **Wenn Programme Ton ausgeben** (Standard an, Liste: `EDCoPilot`): Sobald EDCoPilot spricht, wird das Radio in
  ca. 0,3 s abgesenkt und nach etwa einer Sekunde Stille langsam wieder hochgeregelt. Gemessen wird der Pegel des
  Programms selbst (wie im Windows-Lautstärkemixer), Triebwerks- und Kampfgeräusche des Spiels spielen also keine
  Rolle. Weitere Programme mit Komma ergänzen, z. B. `EDCoPilot, VoiceAttack, EDDI` – gesucht wird nach einem Teil
  des Programmnamens.
- **Bei Ansagen des Spiels** (Standard aus): Elite gibt Bordcomputer-Stimme, Triebwerke und Kampf als einen
  gemeinsamen Ton aus, die Stimme lässt sich daraus nicht herausmessen. Stattdessen liest die App das Spiel-Journal
  mit und senkt bei typischen Ansage-Ereignissen (Andockerlaubnis, Sprung, Abfangen, Angriff, Schilde, Hitze …) für
  eine einstellbare Zeit (Standard 4 s) ab. Das ist eine Näherung: nicht jede Ansage hat ein Ereignis. Die Liste
  steht in der `config.json` unter `duckJournalEvents`.

Tipp: Lässt man die Ansagen von EDCoPilot sprechen statt vom Spiel, greift die genaue erste Variante.

## Raumklang (Kopfhörer)

Unter *Optionen → Raumklang* (Standard aus): Das Radio wird auf Mono gemischt und per HRTF (kopfbezogene
Übertragungsfunktion) an eine feste Stelle um dich herum gesetzt. So passt es zum räumlichen Ton des Spiels.

- **Richtung** (in 15°-Schritten rundherum), **Höhe** und **Abstand** (1–6 m; weiter weg = leiser)
- **Kabineneffekt**: kurzer Hall und der Klang eines kleinen Lautsprechers

Die Stelle ist relativ zum Kopf fest: Sie bewegt sich mit, wenn man ihn dreht (ein Lautsprecher, der im Cockpit
stehen bleibt: siehe unten). Gilt nur für das Radio, nicht für den
Player-Modus. Nur für Kopfhörer; Windows Sonic oder Dolby Atmos für Kopfhörer dabei ausschalten, sonst wird der Ton
eventuell doppelt verräumlicht.

### Lautsprecher in VR

<p align="center"><img src="docs/screenshots/vr-radios.png" alt="Drei 3D-Radios: Röhrenradio, Kofferradio, Küchenradio" width="760"></p>
<p align="center"><sub>Die 3D-Radios von ED Overlay Board, von vorne und von der Seite</sub></p>

Mit [ED Overlay Board](https://github.com/Reddisch/ED-Overlay-Board) (ab 0.14.0) kann der Ton aus einem 3D-Radio kommen,
das man mit den VR-Controllern im Cockpit platziert. Er bleibt dort, wenn man den Kopf bewegt.

1. Im ED Overlay Board ein Fenster vom Typ *3D-Modell* anlegen, ein Radio auswählen und das Fenster `Lautsprecher` nennen.
2. Im ED Webradio *Optionen → Raumklang* einschalten. *Position vom Lautsprecher in VR* ist schon an.
3. In VR das Radio greifen und hinstellen, wo man will. Ab 1 m Abstand wird es leiser.

Wer lieber ein flaches Lautsprecherbild möchte: Fenstertyp *Bilder*, als Bilderordner den Ordner `speaker` neben der
`EDWebradio.exe` eintragen (vollständiger Pfad). Den Rahmen ausschalten; etwa 0,2 m Breite passen.

Das Fenster lässt sich danach ausblenden, der Ton bleibt an seiner Stelle. Es zählt jedes Fenster mit „Lautsprecher“ oder
„Speaker“ im Namen; einen anderen Namen legt `vrSpeakerWindow` unter `spatial` in der `config.json` fest. Ohne VR gilt
die feste Stelle. Die Knöpfe der 3D-Radios sind Deko, bedient wird das Radio in seinem VR-Fenster.

## Player-Modus (YouTube Music, Spotify …)

**RADIO | PLAYER** oben in beiden Fenstern schaltet um. *Player* steuert ein anderes Musikprogramm über die
Windows-Mediensitzungen – dieselben, die das Windows-Medien-Overlay zeigt: YouTube Music im Browser (Chrome, Edge,
Firefox …) oder als Desktop-App, Spotify, Media Player und andere.

- Titel, Interpret, Album, Cover und Fortschritt des laufenden Titels; Play/Pause, weiter, zurück
- Lautstärke und Stumm wirken auf die Lautstärke des Programms im Windows-Lautstärkemixer. Beim Browser ist das
  der ganze Browser (alle Tabs).
- *Absenken bei Sprache* senkt auch das Programm ab und stellt die Lautstärke danach wieder her
- Tastenkürzel, Kommandozeile und Joystick steuern in diesem Modus den Player; die Medientasten der Tastatur gehen
  direkt an das Programm
- *QUELLEN* zeigt alle Programme mit Mediensitzung. *Automatisch* nimmt, was gerade spielt; wählt man ein
  Programm, bleibt es dabei.
- Umschalten auf den Player stoppt das Radio; zurück aufs Radio pausiert das Programm.

## Joystick im VR

Solange man das VR-Fenster im VR ansieht, steuert der Joystick das Radio. Standard: der **Coolie-Hat** (POV-Hat) des
ersten Joysticks, der einen hat, bewegt die Markierung, sein **Trigger** (Taste 1) drückt den markierten Knopf:

| Eingabe (Standard) | Wirkung |
|---|---|
| Hat ↑ / ↓ | Markierung: RADIO / PLAYER → Wiedergabe → Lautstärke → Liste (am Ende geht es oben weiter) |
| Hat ← / → | Markierung in der Zeile: zurück / Abspielen-Stopp / weiter, Lautstärke − / + / Stumm |
| Trigger | markierten Knopf drücken; auf einem Sender: abspielen (läuft er schon: stoppen) |

Festhalten des Hats wiederholt; auch der Trigger auf Lautstärke − / + wiederholt. Änderbar unter *Optionen →
JOYSTICK IM VR-FENSTER*: **BELEGEN** nimmt eine Taste, eine Hat-Richtung oder eine Achsen-Richtung. Unter *DIREKT*
können Abspielen/Stopp, Sender vor/zurück, Lautstärke und Stumm zusätzlich eigene Eingaben bekommen, die ohne
Markierung wirken.

**Fokus:** Windows gibt Joystick-Eingaben an alle Programme, Elite ignoriert sie aber, solange es nicht den Fokus
hat. Mit *Elite solange den Fokus nehmen* (Standard: an) holt sich das VR-Fenster den Fokus, nachdem man es eine
halbe Sekunde angesehen hat – im Kopf steht dann `◆ JOYSTICK` und ein Rahmen erscheint ums Fenster – und gibt ihn
0,3 s nach dem Wegschauen zurück. Ein kurzer Blick nimmt Elite also nicht die Steuerung weg. Solange das VR-Fenster
den Fokus hat, ignoriert Elite **alle** Eingaben, auch den Schub. Ohne die Option sieht Elite die Eingaben ebenfalls;
dann besser im Spiel unbelegte Tasten nehmen.

Braucht ED Overlay Board 0.5.0 oder neuer (es meldet, welches Fenster man ansieht). Das Overlay-Fenster wird über
seinen Namen im ED Overlay Board gefunden – leer = jeder Name, der „radio“ enthält, z. B. „Webradio“.

## Tastenkürzel

Systemweit, im Reiter *Optionen* änderbar (**BELEGEN** anklicken, dann die Tasten drücken):

| Aktion | Standard |
|---|---|
| Abspielen / Stopp | Strg+Alt+P |
| Nächster / vorheriger Sender | Strg+Alt+Bild↓ / Strg+Alt+Bild↑ |
| Lauter / leiser | Strg+Alt+Num + / Strg+Alt+Num − |
| Stumm | Strg+Alt+Num * |

Zusätzlich funktionieren die Medientasten der Tastatur (Play/Pause, Weiter, Zurück).

## Kommandozeile

Läuft das Radio schon, gibt ein zweiter Aufruf den Befehl nur weiter und beendet sich sofort:

```
EDWebradio.exe --play-stop     Abspielen / Stopp umschalten
EDWebradio.exe --play          abspielen (beim ersten Start: letzten Sender abspielen)
EDWebradio.exe --stop
EDWebradio.exe --next          nächster Sender
EDWebradio.exe --prev          vorheriger Sender
EDWebradio.exe --volume-up     +5 %
EDWebradio.exe --volume-down   −5 %
EDWebradio.exe --mute          stumm ein/aus
```

So lassen sich die Funktionen z. B. in VoiceAttack („Execute an external application“), auf einem Stream Deck oder
über die Joystick-Software auf HOTAS-Tasten legen.

## Dateien

`config.json` (Senderliste und Einstellungen) und `EDWebradio.log` liegen neben der exe. Ist der Ordner
schreibgeschützt, wird `%LOCALAPPDATA%\EDWebradio` verwendet (siehe *Optionen → Datenordner*).

Die Senderliste lässt sich auch von Hand bearbeiten:

```json
"stations": [
  { "name": "Hutton Orbital Radio", "url": "https://quincy.torontocast.com/hutton", "genre": "Elite Dangerous Community" }
]
```

## Voraussetzungen

Windows 10 (1903+) oder 11. Bei Windows-„N“-Editionen muss das Media Feature Pack installiert sein.

## Selbst bauen

Visual Studio 2022 mit „Desktopentwicklung mit C++“, CMake ≥ 3.20:

```
cmake -S . -B build -A x64
cmake --build build --config Release
```

Dear ImGui und nlohmann/json werden beim Konfigurieren automatisch geladen. Ergebnis: `build\bin\Release\EDWebradio.exe`.

```
src/
  main.cpp          Start, nur eine Instanz, Befehle an die laufende Instanz
  App.*             Fenster, D3D11, Nachrichten (VR-Klicks als Fensternachrichten), Wiedergabelogik
  Ui.cpp            Oberfläche (Dear ImGui, eigene Zeichenfunktionen im Cockpit-Stil)
  Player.*          Windows.Media.Playback, Medien-Overlay, Pegelmessung
  SpatialPlayer.*   Raumklang: Windows.Media.Audio (AudioGraph) mit HRTF und Kabineneffekt
  VrSpeaker.*       Lautsprecher in VR: Kopf- und Fensterposition aus ED Overlay Board
  Icy.*             Titel aus dem Stream (ICY-Metadaten)
  Duck.*            Absenken: Tonpegel anderer Programme, Spiel-Journal
  RadioBrowser.*    Sendersuche (radio-browser.info)
  Http.*            WinHTTP, Playlists auflösen
  Joystick.*        Joystick (WinMM), Blickrichtung aus ED Overlay Board, Fokuswechsel
  Media.*           Player-Modus: Windows-Mediensitzungen, Cover, Lautstärke des Programms
  Config.*, Hotkeys.*, Lang.h, Log.*
```

## Rechtliches

Lizenz: MIT (siehe [LICENSE](LICENSE)). Verwendet [Dear ImGui](https://github.com/ocornut/imgui) (MIT) und
[nlohmann/json](https://github.com/nlohmann/json) (MIT). Senderdaten von [radio-browser.info](https://www.radio-browser.info).
Elite Dangerous ist eine Marke von Frontier Developments plc. Dieses Projekt ist ein inoffizielles Fan-Werkzeug und
steht in keiner Verbindung zu Frontier Developments. Die Rechte an den Programmen der Radiosender liegen bei den Sendern.
