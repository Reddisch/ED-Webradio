# ED Webradio

[Deutsch](README.de.md) | **English**

Internet radio in the cockpit style of **Elite Dangerous**, built as a companion for
[ED Overlay Board](https://github.com/Reddisch/ED-Overlay-Board): the window is mirrored into VR and can be operated
there with controllers or hand tracking.

> **Note:** This program was created with the help of AI (Claude by Anthropic).

<p align="center">
  <img src="docs/screenshots/radio.png" alt="Desktop window playing Hutton Orbital Radio" width="420">
  &nbsp;
  <img src="docs/screenshots/vr-window.png" alt="Simplified VR window" width="370">
</p>
<p align="center"><sub>Desktop window (left) and the simplified VR window for the cockpit (right)</sub></p>

**[⬇ Download the latest release](https://github.com/Reddisch/ED-Webradio/releases/latest)** – unzip, start
`EDWebradio.exe`, done.

## Features

- **Plays** MP3, AAC and HLS streams as well as `.pls`/`.m3u` playlists, using Windows' built-in media playback
  (no extra codecs)
- **Now playing** from ICY metadata ("Artist – Title"), long titles scroll
- **Station search** in the free [radio-browser.info](https://www.radio-browser.info) database (50,000+ stations), by
  name or genre. Tap to listen, **+** to save
- **Station list:** reorder, rename, remove, add your own stream URLs. Comes with *Hutton Orbital Radio* (ED community
  radio) and the SomaFM space/ambient channels, among others
- **Automatic reconnect** when a stream drops
- **Signal display**, segmented volume bar, mute
- Free **HUD colour** (like the in-game HUD colour), **display size** 60–250 %
- **Global hotkeys** (they work while Elite has the focus), the keyboard's **media keys** and the Windows media overlay
- **Spatial sound** (headphones, new in 1.1.0 beta): the radio comes from a place in the cockpit instead of from inside your head,
  in VR also from a 3D radio you put anywhere in the cockpit (see [Loudspeaker in VR](#loudspeaker-in-vr))
- **Player mode**: remote for YouTube Music (browser or app), Spotify and any other program Windows knows as
  media playback – title, artist, cover, progress, play/pause, next/previous, the program's volume and ducking
- **Joystick in VR**: look at the VR window, move the highlight with the coolie hat and press with the trigger
  (any button / axis can be assigned); look away and the joystick belongs to the game again
- **Remote control from the command line**, e.g. for VoiceAttack, EDCoPilot, Stream Deck or HOTAS software
- German / English, galactic date (3312) and UTC time like in the game
- A single `.exe`, no installation needed

<table>
  <tr>
    <td align="center"><img src="docs/screenshots/search.png" alt="Station search by genre" width="270"><br><sub>Station search by name or genre</sub></td>
    <td align="center"><img src="docs/screenshots/options.png" alt="Options: language and HUD colour" width="270"><br><sub>Options: language, HUD colour …</sub></td>
    <td align="center"><img src="docs/screenshots/hud-cyan.png" alt="Same window in a cyan HUD colour" width="270"><br><sub>… in any HUD colour you like</sub></td>
  </tr>
</table>

## Using it with ED Overlay Board

The program has **two windows**:

- **Desktop window**: everything (search, editing the station list, options).
- **VR window** ("ED Webradio VR"): only the essentials, large and easy to read: status, station and title (two lines
  instead of scrolling text), previous / play-stop / next, volume with big − / + buttons, mute and the station list.
  It has no taskbar button and may stay behind the game.

To get the VR window into the cockpit:

1. Start `EDWebradio.exe` (the VR window opens next to it; switch it on/off under *Options → VR window*).
2. In ED Overlay Board add a window of type **window**: program **EDWebradio.exe** and title contains
   **Webradio VR** (otherwise the board might pick the desktop window). Directly in the Overlay Board's `config.json`:

   ```json
   { "name": "Radio", "type": "window", "processName": "EDWebradio.exe", "titleContains": "Webradio VR",
     "position": [0.45, -0.25, -0.55], "rotation": [-25, -30, 0], "width": 0.28 }
   ```
3. Optionally bind a key in the Overlay Board to `toggleWindow` with `"window": "Radio"`.

The text in the VR window follows its width: a bigger window is **sharper** in VR, the layout stays the same. The text
size can also be set under *Options → VR window*; **SHOW** brings the window to the front on the desktop (drag it by
its top bar, resize it at the edges).

In VR: trigger or pinch clicks; swiping or the thumbstick scrolls the station list; tapping or scrolling on the volume
bar changes the volume.

**Important:** the windows may be behind the game but must not be minimized. That is why the desktop window's **_**
button (and clicking the taskbar icon) only sends it to the back.

## Lowering the radio while someone speaks

Under *Options → Lower for speech* (level adjustable, default **30 %** of the set volume):

- **While programs play sound** (default on, list: `EDCoPilot`): as soon as EDCoPilot speaks, the radio is lowered
  within ~0.3 s and comes back up slowly after about a second of silence. The program's own level is measured (like
  in the Windows volume mixer), so the game's engine and combat sounds do not matter. Add more programs separated by
  commas, e.g. `EDCoPilot, VoiceAttack, EDDI`; a part of the program name is enough.
- **On game announcements** (default off): Elite outputs the ship's voice, engines and combat as one sound, so the
  voice cannot be measured on its own. Instead the app follows the game journal and lowers the radio for an adjustable
  time (default 4 s) on typical announcement events (docking granted, jump, interdiction, attack, shields, heat …).
  This is an approximation: not every announcement has an event. The list is `duckJournalEvents` in `config.json`.

Tip: if EDCoPilot speaks the announcements instead of the game, the exact first option covers them.

## Spatial sound (headphones)

Under *Options → Spatial sound* (default off): the radio is mixed down to mono and rendered at a fixed place around
you with a head-related transfer function (HRTF), so it blends in with the game's own spatial audio.

- **Direction** (in steps of 15°, all the way round), **height** and **distance** (1–6 m; further away = quieter)
- **Cabin effect**: a short reverb and the sound of a small loudspeaker

The place is fixed relative to your head: it moves along when you turn it (see below for a loudspeaker that stays in
the cockpit). Works for the radio only, not in the player
mode. For headphones only; switch off Windows Sonic or Dolby Atmos for headphones, otherwise the sound may be
spatialized twice.

### Loudspeaker in VR

<p align="center"><img src="docs/screenshots/vr-radios.png" alt="Three 3D radios: valve radio, portable radio, kitchen radio" width="760"></p>
<p align="center"><sub>The 3D radios of ED Overlay Board, from the front and from the side</sub></p>

With [ED Overlay Board](https://github.com/Reddisch/ED-Overlay-Board) (0.14.0 or newer) the radio can sound from a 3D
radio that you place in the cockpit with the VR controllers. The sound stays there when you move your head.

1. In ED Overlay Board add a window of the type *3D model*, choose a radio and name the window `Speaker`.
2. In ED Webradio switch on *Options → Spatial sound*. *Position of the loudspeaker in VR* is already on.
3. In VR grab the radio and put it where you like. Farther away than 1 m it gets quieter.

If you prefer a flat loudspeaker picture: window type *images*, with the `speaker` folder next to `EDWebradio.exe` as its
image folder (the full path). Switch off the frame; a width of about 0.2 m looks right.

You can hide the window afterwards, the sound stays at its place. Any window with "speaker" or "lautsprecher" in its
name works; `vrSpeakerWindow` under `spatial` in `config.json` sets another name. Without VR the fixed place applies.
The knobs of the 3D radios are decoration, the radio is operated in its VR window.

## Player mode (YouTube Music, Spotify …)

**RADIO | PLAYER** at the top of both windows switches the mode. *Player* controls another music program through
the Windows media sessions – the same ones the Windows media overlay shows: YouTube Music in the browser (Chrome,
Edge, Firefox …) or as a desktop app, Spotify, Media Player and others.

- Title, artist, album, cover and progress of the current track; play/pause, next, previous
- Volume and mute act on the program's volume in the Windows volume mixer. With a browser that is the whole
  browser (all tabs).
- *Lower for speech* lowers the program too, and restores its volume afterwards
- Hotkeys, the command line and the joystick control the player in this mode; the keyboard's media keys go
  straight to the program
- *SOURCES* lists every program with a media session. *Automatic* takes whatever plays right now; pick a
  program to stick with it.
- Switching to the player stops the radio; switching back pauses the program.

## Joystick in VR

While you look at the VR window in VR, the joystick controls the radio. Default: the **coolie hat** (POV hat) of the
first joystick that has one moves the highlight, its **trigger** (button 1) presses the highlighted button:

| Input (default) | Action |
|---|---|
| Hat ↑ / ↓ | highlight: RADIO / PLAYER → play controls → volume → list (wraps around) |
| Hat ← / → | highlight within a row: previous / play-stop / next, volume − / + / mute |
| Trigger | press the highlighted button; on a station: play it (stop if it is playing) |

Holding the hat repeats; holding the trigger on volume − / + repeats too. Change it under *Options → JOYSTICK IN
THE VR WINDOW*: **ASSIGN** takes a button, a hat direction or an axis direction. Under *DIRECT* play/stop, next,
previous, volume and mute can also get inputs of their own that act without the highlight.

**Focus:** Windows gives joystick input to every program, but Elite ignores it while it does not have the focus.
With *Take the focus from Elite meanwhile* (on by default) the VR window takes the focus after you have looked at
it for half a second – its header shows `◆ JOYSTICK` and a frame appears around the window – and gives it back
0.3 s after you look away. A short glance does not take Elite's controls away. While the VR window has the focus
Elite ignores **all** input, including the throttle. Without the option Elite sees the inputs too; then use
inputs that are unbound in the game.

Needs ED Overlay Board 0.5.0 or later (it publishes which window you are looking at). The overlay window is found
by its name in ED Overlay Board – empty = any name containing "radio", e.g. "Webradio".

## Hotkeys

System-wide, change them under *Options* (click **ASSIGN**, then press the keys):

| Action | Default |
|---|---|
| Play / stop | Ctrl+Alt+P |
| Next / previous station | Ctrl+Alt+PageDown / Ctrl+Alt+PageUp |
| Volume up / down | Ctrl+Alt+Num + / Ctrl+Alt+Num − |
| Mute | Ctrl+Alt+Num * |

The keyboard's media keys (play/pause, next, previous) work as well.

## Command line

If the radio is already running, a second start only passes the command on and exits right away:

```
EDWebradio.exe --play-stop     toggle play / stop
EDWebradio.exe --play          play (on first start: play the last station)
EDWebradio.exe --stop
EDWebradio.exe --next          next station
EDWebradio.exe --prev          previous station
EDWebradio.exe --volume-up     +5 %
EDWebradio.exe --volume-down   −5 %
EDWebradio.exe --mute          toggle mute
```

## Files

`config.json` (station list and settings) and `EDWebradio.log` are stored next to the exe. If that folder is
read-only, `%LOCALAPPDATA%\EDWebradio` is used instead (see *Options → Data folder*).

## Requirements

Windows 10 (1903+) or 11. On Windows "N" editions the Media Feature Pack must be installed.

## Building

Visual Studio 2022 with "Desktop development with C++", CMake ≥ 3.20:

```
cmake -S . -B build -A x64
cmake --build build --config Release
```

Dear ImGui and nlohmann/json are downloaded at configure time. Output: `build\bin\Release\EDWebradio.exe`.

## Legal

License: MIT (see [LICENSE](LICENSE)). Uses [Dear ImGui](https://github.com/ocornut/imgui) (MIT) and
[nlohmann/json](https://github.com/nlohmann/json) (MIT). Station data from [radio-browser.info](https://www.radio-browser.info).
Elite Dangerous is a trademark of Frontier Developments plc. This is an unofficial fan tool and is not affiliated with
Frontier Developments. The radio programmes belong to their stations.
