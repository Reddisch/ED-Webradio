#pragma once

// UI texts, German / English
#define EDWR_STRINGS(X)                                                                                  \
  X(AppSub, "AUDIO-KOMMUNIKATION", "AUDIO COMMS")                                                        \
  X(NowPlaying, "EMPFANG", "RECEIVING")                                                                  \
  X(NoStation, "KEIN SENDER GEWÄHLT", "NO STATION SELECTED")                                             \
  X(PickStation, "Sender aus der Liste wählen", "Choose a station from the list")                       \
  X(StStopped, "OFFLINE", "OFFLINE")                                                                     \
  X(StConnecting, "VERBINDE", "CONNECTING")                                                              \
  X(StBuffering, "PUFFERE", "BUFFERING")                                                                 \
  X(StLive, "LIVE", "LIVE")                                                                              \
  X(StRetry, "NEUER VERSUCH", "RETRYING")                                                                \
  X(StError, "STÖRUNG", "FAILURE")                                                                       \
  X(ErrNetwork, "Keine Verbindung zum Sender", "Cannot reach the station")                               \
  X(ErrFormat, "Stream-Format wird nicht unterstützt", "Stream format not supported")                    \
  X(ErrOther, "Wiedergabe fehlgeschlagen", "Playback failed")                                            \
  X(ErrSpatial, "Raumklang auf diesem Audiogerät nicht möglich", "Spatial sound failed on this audio device") \
  X(Spatial, "RAUMKLANG (KOPFHÖRER)", "SPATIAL SOUND (HEADPHONES)") \
  X(SpatialOn, "Radio klingt von einer Stelle im Cockpit", "Radio sounds from a place in the cockpit") \
  X(SpDirection, "Richtung", "Direction") \
  X(SpHeight, "Höhe", "Height") \
  X(SpDistance, "Abstand", "Distance") \
  X(SpCabin, "Kabineneffekt (kurzer Hall, Lautsprecherklang)", "Cabin effect (short reverb, speaker sound)") \
  X(SpFront, "vorne", "ahead") \
  X(SpBack, "hinten", "behind") \
  X(SpLeft, "links", "left") \
  X(SpRight, "rechts", "right") \
  X(SpVr, "Position vom Lautsprecher in VR (ED Overlay Board)", "Position of the loudspeaker in VR (ED Overlay Board)") \
  X(SpVrNow, "Lautsprecher", "Loudspeaker") \
  X(SpVrNoGame, "VR läuft nicht: Es gilt die feste Stelle.", "VR not running: the fixed place applies.") \
  X(SpVrOld, "Dieses ED Overlay Board meldet keine Positionen: Bitte aktualisieren.", \
    "This ED Overlay Board does not report positions: please update it.") \
  X(SpVrNoWindow, "Kein Fenster \"Lautsprecher\" im ED Overlay Board: Es gilt die feste Stelle.", \
    "No window \"Speaker\" in ED Overlay Board: the fixed place applies.") \
  X(SpVrNoHead, "Headset wird gerade nicht erfasst.", "The headset is not tracked right now.") \
  X(SpHint, "Nur Radio, nicht Player. Die feste Stelle bewegt sich mit dem Kopf mit, der Lautsprecher in VR bleibt " \
    "im Cockpit stehen. Windows Sonic / Dolby Atmos für Kopfhörer dabei am besten ausschalten.", \
    "Radio only, not the player. The fixed place moves along with your head, the loudspeaker in VR stays in the cockpit. " \
    "Best switch off Windows Sonic / Dolby Atmos for headphones.") \
  X(NoTitle, "Keine Titelinformation", "No track information")                                           \
  X(Save, "MERKEN", "SAVE")                                                                              \
  X(Saved, "GESPEICHERT", "SAVED")                                                                       \
  X(Signal, "SIGNAL", "SIGNAL")                                                                          \
  X(Volume, "LAUTSTÄRKE", "VOLUME")                                                                      \
  X(Muted, "STUMM", "MUTED")                                                                             \
  X(TabStations, "SENDER", "STATIONS")                                                                   \
  X(TabSearch, "SUCHE", "SEARCH")                                                                        \
  X(TabOptions, "OPTIONEN", "OPTIONS")                                                                   \
  X(Up, "HOCH", "UP")                                                                                    \
  X(Down, "RUNTER", "DOWN")                                                                              \
  X(Rename, "UMBENENNEN", "RENAME")                                                                      \
  X(Remove, "ENTFERNEN", "REMOVE")                                                                       \
  X(Sure, "SICHER?", "SURE?")                                                                            \
  X(Ok, "OK", "OK")                                                                                      \
  X(Cancel, "ABBRECHEN", "CANCEL")                                                                       \
  X(AddStation, "+ EIGENER SENDER", "+ CUSTOM STATION")                                                  \
  X(Name, "NAME", "NAME")                                                                                \
  X(Url, "STREAM-URL", "STREAM URL")                                                                     \
  X(SaveBtn, "SPEICHERN", "SAVE")                                                                        \
  X(UrlInvalid, "URL muss mit http:// oder https:// beginnen", "URL must start with http:// or https://") \
  X(EmptyList, "Noch keine Sender gespeichert. Unter SUCHE gibt es tausende.",                           \
    "No stations saved yet. Thousands are waiting under SEARCH.")                                        \
  X(SearchHint, "Sendername …", "Station name …")                                                        \
  X(SearchBtn, "SUCHEN", "SEARCH")                                                                       \
  X(Genres, "GENRES", "GENRES")                                                                          \
  X(Scanning, "SCANNE FREQUENZEN …", "SCANNING FREQUENCIES …")                                           \
  X(NoResults, "Keine Sender gefunden", "No stations found")                                             \
  X(SearchError, "Suche fehlgeschlagen", "Search failed")                                                \
  X(Results, "SENDER GEFUNDEN", "STATIONS FOUND")                                                        \
  X(SearchIntro, "Name eingeben oder ein Genre wählen. Antippen = reinhören, + = merken.",               \
    "Enter a name or pick a genre. Tap = listen, + = save.")                                             \
  X(Source, "Datenbank: radio-browser.info", "Database: radio-browser.info")                             \
  X(Language, "SPRACHE", "LANGUAGE")                                                                     \
  X(HudColor, "HUD-FARBE", "HUD COLOUR")                                                                 \
  X(UiSize, "ANZEIGEGRÖSSE", "DISPLAY SIZE")                                                             \
  X(Behaviour, "VERHALTEN", "BEHAVIOUR")                                                                 \
  X(Autoplay, "Beim Start letzten Sender abspielen", "Play last station on start")                       \
  X(OnTop, "Immer im Vordergrund", "Always on top")                                                      \
  X(Hotkeys, "TASTENKÜRZEL (SYSTEMWEIT)", "HOTKEYS (SYSTEM-WIDE)")                                       \
  X(Assign, "BELEGEN", "ASSIGN")                                                                         \
  X(PressKey, "TASTE DRÜCKEN … (ESC)", "PRESS KEY … (ESC)")                                              \
  X(HkPlayStop, "Abspielen / Stopp", "Play / stop")                                                      \
  X(HkNext, "Nächster Sender", "Next station")                                                           \
  X(HkPrev, "Vorheriger Sender", "Previous station")                                                     \
  X(HkVolUp, "Lauter", "Volume up")                                                                      \
  X(HkVolDown, "Leiser", "Volume down")                                                                  \
  X(HkMute, "Stumm", "Mute")                                                                             \
  X(HkTaken, "von anderem Programm belegt", "used by another program")                                   \
  X(HkInvalid, "ungültig", "invalid")                                                                    \
  X(HkNone, "—", "—")                                                                                    \
  X(HkNote, "Die Medientasten der Tastatur funktionieren ebenfalls.",                                    \
    "The keyboard's media keys work as well.")                                                           \
  X(DataFolder, "DATENORDNER", "DATA FOLDER")                                                            \
  X(Open, "ÖFFNEN", "OPEN")                                                                              \
  X(OverlayTitle, "ED OVERLAY BOARD", "ED OVERLAY BOARD")                                                \
  X(OverlayHint,                                                                                         \
    "Für VR das VR-Fenster ins Overlay Board holen: neues Fenster vom Typ \"window\", Programm "          \
    "EDWebradio.exe, Titel enthält \"Webradio VR\". Das VR-Fenster darf hinter dem Spiel liegen, "      \
    "aber nicht minimiert sein. Ein größeres VR-Fenster ist im VR schärfer, die Aufteilung bleibt gleich.", \
    "For VR, mirror the VR window in ED Overlay Board: new window of type \"window\", program "           \
    "EDWebradio.exe, title contains \"Webradio VR\". The VR window may be behind the game but must "    \
    "not be minimized. A bigger VR window is sharper in VR, the layout stays the same.")                 \
  X(Duck, "ABSENKEN BEI SPRACHE", "LOWER FOR SPEECH")                                                    \
  X(DuckTo, "Radio absenken auf", "Lower radio to")                                                      \
  X(DuckPrograms, "Wenn diese Programme Ton ausgeben", "While these programs play sound")                \
  X(DuckProgramsHint, "Teile der Programmnamen, mit Komma getrennt - z. B. EDCoPilot, VoiceAttack, EDDI", \
    "Parts of the program names, comma separated - e.g. EDCoPilot, VoiceAttack, EDDI")                    \
  X(DuckJournal, "Bei Ansagen des Spiels (über Spiel-Ereignisse, ungefähr)",                             \
    "On game announcements (via game events, approximate)")                                              \
  X(DuckSeconds, "Dauer je Ansage", "Duration per announcement")                                         \
  X(DuckJournalHint, "Ereignisse wie Andockerlaubnis, Sprung, Schilde, Angriff. Liste in config.json "   \
    "(duckJournalEvents).", "Events like docking granted, jump, shields, attack. List in config.json "    \
    "(duckJournalEvents).")                                                                              \
  X(JournalMissing, "Spiel-Journal nicht gefunden", "Game journal not found")                            \
  X(DuckNow, "Gerade abgesenkt", "Lowered now")                                                          \
  X(DuckIdle, "Nicht abgesenkt", "Not lowered")                                                          \
  X(Ducked, "LEISER", "LOWERED")                                                                         \
  X(VrWindow, "VR-FENSTER", "VR WINDOW")                                                                 \
  X(VrShow, "VR-Fenster anzeigen (vereinfachte Bedienung)", "Show VR window (simplified controls)")     \
  X(VrText, "Textgröße", "Text size")                                                                    \
  X(VrFront, "ZEIGEN", "SHOW")                                                                           \
  X(ToBack, "In den Hintergrund", "Send to back")                                                        \
  X(Quit, "Beenden", "Quit")                                                                             \
  X(ModeRadio, "RADIO", "RADIO")                                                                         \
  X(ModePlayer, "PLAYER", "PLAYER")                                                                      \
  X(MediaPanel, "WIEDERGABE", "PLAYBACK")                                                                \
  X(MediaNone, "KEINE MUSIK-APP", "NO MUSIC APP")                                                        \
  X(MediaNoneHint, "YouTube Music (Browser oder App), Spotify o. ä. starten - es erscheint hier, sobald es spielt.", \
    "Start YouTube Music (browser or app), Spotify or similar - it shows up here as soon as it plays.")   \
  X(MediaNoTitle, "Kein Titel", "No title")                                                              \
  X(MsPlaying, "SPIELT", "PLAYING")                                                                      \
  X(MsPaused, "PAUSE", "PAUSED")                                                                         \
  X(MsStopped, "GESTOPPT", "STOPPED")                                                                    \
  X(MsChanging, "LÄDT", "LOADING")                                                                       \
  X(MsNone, "KEINE QUELLE", "NO SOURCE")                                                                 \
  X(TabSources, "QUELLEN", "SOURCES")                                                                    \
  X(SrcAuto, "AUTOMATISCH  ·  was gerade spielt", "AUTOMATIC  ·  whatever plays")                        \
  X(SourcesHint,                                                                                         \
    "Alle Programme, die Windows als Medienwiedergabe kennt (wie im Medien-Overlay): YouTube Music im "  \
    "Browser oder als App, Spotify, Media Player … Die Lautstärke ist die des Programms im "              \
    "Windows-Lautstärkemixer - beim Browser gilt sie für alle Tabs. Absenken bei Sprache wirkt auch hier.", \
    "All programs Windows knows as media playback (as in the media overlay): YouTube Music in the "       \
    "browser or as an app, Spotify, Media Player … The volume is the program's volume in the Windows "    \
    "volume mixer - with a browser it applies to all tabs. Lowering for speech works here too.")        \
  X(VolNotFound, "LAUTSTÄRKE NICHT GEFUNDEN", "VOLUME NOT FOUND")                                                                               X(JoySection, "JOYSTICK IM VR-FENSTER", "JOYSTICK IN THE VR WINDOW")                                     X(JoyEnable, "Per Joystick steuern, solange man das VR-Fenster ansieht",                                   "Control with the joystick while looking at the VR window")                                            X(JoyTakeFocus, "Elite solange den Fokus nehmen (Elite ignoriert dann den Joystick)",                      "Take the focus from Elite meanwhile (Elite then ignores the joystick)")                               X(JoyPress, "TASTE / HAT / ACHSE …", "BUTTON / HAT / AXIS …")                                            X(JoyButton, "Taste", "Button")                                                                        \
  X(NavUp, "Menü hoch", "Menu up")                                                                       \
  X(NavDown, "Menü runter", "Menu down")                                                                 \
  X(NavLeft, "Menü links", "Menu left")                                                                  \
  X(NavRight, "Menü rechts", "Menu right")                                                               \
  X(NavSelect, "Auswählen", "Select")                                                                    \
  X(JoyMenu, "MENÜ (MARKIERUNG IM VR-FENSTER)", "MENU (HIGHLIGHT IN THE VR WINDOW)")                     \
  X(JoyDirect, "DIREKT", "DIRECT")                                                                          X(JoyAxis, "Achse", "Axis")                                                                              X(JoyWindowName, "Fenstername im ED Overlay Board", "Window name in ED Overlay Board")                   X(JoyWindowHint, "leer = jedes Fenster mit \"radio\" im Namen", "empty = any window with \"radio\" in its name")   X(JoyDevices, "Joystick(s)", "joystick(s)")                                                              X(JoyVr, "VR-Fenster", "VR window")                                                                      X(JoyHeld, "gedrückt", "held")                                                                           X(GazeNoGame, "VR läuft nicht", "VR not running")                                                        X(GazeNoWindow, "Fenster nicht gefunden", "window not found")                                            X(GazeNotLooking, "nicht angeschaut", "not looked at")                                                   X(GazeLooking, "angeschaut", "looked at")                                                                X(JoyNote,                                                                                                 "Schaut man das VR-Fenster eine halbe Sekunde an, bekommt es den Fokus: die Eingaben steuern dann "      "das Radio und Elite ignoriert den Joystick (auch den Schub). Wegschauen gibt Elite den Fokus "          "zurück. Mit dem Hat die Markierung bewegen, mit dem Trigger den markierten Knopf drücken; DIREKT "     \
    "belegte Eingaben wirken sofort. Ohne die Option sieht Elite die Eingaben ebenfalls. BELEGEN nimmt eine Taste, eine "            "Hat-Richtung oder eine Achsen-Richtung. Braucht ED Overlay Board 0.5.0 oder neuer.",                    "Look at the VR window for half a second and it takes the focus: the inputs then control the "           "radio and Elite ignores the joystick (throttle too). Looking away gives Elite the focus back. "         "Move the highlight with the hat, press the highlighted button with the trigger; DIRECT inputs act "  \
    "at once. Without the option Elite sees the inputs as well. ASSIGN takes a button, a hat direction or an "        "axis direction. Needs ED Overlay Board 0.5.0 or later.")

enum class S {
#define EDWR_ENUM(id, de, en) id,
  EDWR_STRINGS(EDWR_ENUM)
#undef EDWR_ENUM
      Count
};

inline bool g_english = false;

inline const char* T(S id) {
  static const char* de[] = {
#define EDWR_DE(id, de, en) de,
      EDWR_STRINGS(EDWR_DE)
#undef EDWR_DE
  };
  static const char* en[] = {
#define EDWR_EN(id, de, en) en,
      EDWR_STRINGS(EDWR_EN)
#undef EDWR_EN
  };
  return (g_english ? en : de)[(int)id];
}
