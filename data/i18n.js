// Language of the web interface: German (original) or English.
// The pages are written in German; for English the texts are translated when
// displayed – including everything scripts insert later (MutationObserver), as well as
// alert()/confirm(). Each browser remembers the choice (localStorage).
(function () {
    "use strict";

    const EN = {
        // --- Navigation, shared ---
        "Live": "Live", "System": "System", "Gespeichert": "Saved", "Fehler:": "Error:", "Abbrechen": "Cancel",
        "Bearbeiten": "Edit", "Verwerfen": "Discard", "Ungespeicherte Änderungen": "Unsaved changes",
        "Der Controller hat die Aktion abgelehnt.": "The controller refused the action.",
        "Keine Verbindung zum Controller.": "No connection to the controller.",
        "Die Liste wurde inzwischen geändert – bitte neu versuchen": "The list was changed in the meantime – please try again",
        "Die Lampenliste wurde inzwischen woanders geändert": "The lamp list was changed elsewhere in the meantime",
        "Achtung: Die Lampenliste wurde auf einem anderen Gerät geändert": "Note: the lamp list was changed on another device",
        "Die Lampenliste wurde inzwischen auf einem anderen Gerät geändert. OK = die aktuelle Liste laden (deine Änderungen hier gehen verloren) Abbrechen = hier weiterbearbeiten":
            "The lamp list was changed on another device in the meantime.\n\nOK = load the current list (your changes here are lost)\nCancel = keep editing here",
        "Cue entfernen": "Remove cue", "Preset löschen": "Delete preset", "Position löschen": "Delete position",
        "Test konnte nicht starten": "Test could not start", "Fehler beim Beenden!": "Error while stopping!",

        // --- Live page ---
        "Farbe & Stimmung": "Color & mood", "Musik": "Music", "Strobe & Weiß": "Strobe & white",

        // --- Lamps & DMX page ---
        "Lampen & DMX": "Lamps & DMX",
        "Welche Lampen an welcher DMX-Adresse hängen und wie ihre Kanäle belegt sind. Änderungen werden erst mit „Speichern“ übernommen.":
            "Which lamps are at which DMX address and how their channels are laid out. Changes apply only after “Save”.",
        "Startadresse": "Start address", "Anzahl": "Count", "Lampen hinzufügen": "Add lamps", "z. B. PAR": "e.g. PAR",
        "Noch keine Lampen angelegt. Unten den Typ wählen und hinzufügen.": "No lamps yet. Choose a type below and add them.",
        "Mehrere Lampen werden durchnummeriert (PAR 1, PAR 2 …) und bekommen lückenlos aufeinanderfolgende Adressen. Die Reihenfolge der Liste ist auch die Reihenfolge für Lauflicht & Co. – mit ▲ ▼ änderst du sie.":
            "Several lamps are numbered (PAR 1, PAR 2 …) and get consecutive addresses without gaps. The order of the list is also the order for chases & co. – change it with ▲ ▼.",
        "Adressen neu durchnummerieren": "Renumber addresses",
        "Alle Startadressen in der Reihenfolge der Liste lückenlos ab Kanal 1 neu vergeben? Die Adressen an den Lampen musst du danach entsprechend einstellen.":
            "Reassign all start addresses in list order, without gaps, starting at channel 1? You then have to set the addresses on the lamps accordingly.",
        "So viele Lampen passen nicht mehr bis Kanal 512.": "That many lamps don't fit below channel 512.",
        "Die Lampen passen nicht in die Kanäle 1–512.": "The lamps don't fit into channels 1–512.",
        "Zuerst einen Lampentyp anlegen.": "Create a lamp type first.",
        "von 512 Kanälen belegt": "of 512 channels used", "Erst speichern": "Save first",
        "Kopie": "Copy", "Duplizieren": "Duplicate", "nach oben": "move up", "nach unten": "move down",
        "Lampe": "lamp", "Kan.": "ch.",
        "Adressbelegung": "Address map", "DMX-Kanal 1–512, eine Zeile = 32 Kanäle": "DMX channel 1–512, one row = 32 channels",
        "frei": "free", "Lampe (Farbe je Lampe)": "Lamp (one color each)", "Überschneidung": "Overlap",
        "Tippe auf einen belegten Kanal, um die Lampe in der Liste zu finden.": "Tap a used channel to find the lamp in the list.",
        "Lampentypen": "Lamp types", "Kanalbelegung je Gerätemodell": "Channel layout per model",
        "Neuer Lampentyp": "New lamp type", "Lampentyp bearbeiten": "Edit lamp type", "Vorlage": "Template",
        "z. B. PAR7": "e.g. PAR7", "Anzahl Kanäle": "Number of channels", "Änderung übernehmen": "Apply change",
        "Noch keine Typen angelegt.": "No types yet.",
        "Trage ein, auf welchem Kanal der Lampe die Funktion liegt – so wie in der Anleitung (1 = erster Kanal). Leer lassen, wenn die Lampe die Funktion nicht hat. Kanäle ohne Funktion (z. B. Strobe, Modus) sendet der Controller mit 0.":
            "Enter the lamp channel each function is on – as in the manual (1 = first channel). Leave empty if the lamp doesn't have the function. Channels without a function (e.g. strobe, mode) are sent as 0.",
        "Bitte einen Typnamen eingeben.": "Please enter a type name.",
        "Bitte die Anzahl der Kanäle eingeben.": "Please enter the number of channels.",
        "Typ übernommen – zum Übernehmen speichern": "Type updated – save to apply",
        "wird sofort gespeichert": "saved immediately", "Stoß bei Drop (s)": "Burst on drop (s)",
        "Automatisch alle (Min)": "Automatically every (min)", "für (s)": "for (s)",
        "Kanal 0 = keine Nebelmaschine. Den Kanal nicht für eine Lampe verwenden. „Alle 0 Min“ = kein automatischer Nebel. Ob bei Drops genebelt wird, stellst du auf der Live-Seite ein. Der Nebelkanal wirkt unabhängig von Master und Blackout.":
            "Channel 0 = no fog machine. Don't use the channel for a lamp. “Every 0 min” = no automatic fog. Whether to fog on drops is set on the Live page. The fog channel is independent of master and blackout.",
        "Konfiguration konnte nicht geladen werden": "Could not load the configuration",
        "Es gibt Fehler in der Adressbelegung (rot markiert). Trotzdem speichern?":
            "There are errors in the address map (marked red). Save anyway?",
        "Gespeichert und übernommen": "Saved and applied", "Übernommen – wird gespeichert …": "Applied – saving …",
        "Speichern im Controller fehlgeschlagen – wird automatisch erneut versucht.": "Saving in the controller failed – it will be retried automatically.",
        "Alle ungespeicherten Änderungen verwerfen?": "Discard all unsaved changes?",

        // --- System page ---
        "Netzwerk, Zugang, Zeitplan, Anbindung an andere Geräte und Wartung.":
            "Network, access, schedule, connection to other devices and maintenance.",
        "IP:": "IP:", "Verbinden & neu starten": "Connect & restart",
        "Der Controller startet danach neu und ist unter http://dmx-controller.local erreichbar. Klappt die Verbindung nicht, öffnet er nach einer Minute wieder seinen Hotspot „DMX-Controller“.":
            "The controller then restarts and can be reached at http://dmx-controller.local. If the connection fails, it opens its hotspot “DMX-Controller” again after one minute.",
        "Zugang & Passwörter": "Access & passwords",
        "Die Zeit kommt aus dem Internet (WLAN nötig); ohne Uhrzeit bleibt das Licht an. Außerhalb der Zeit ist alles dunkel – auf der Live-Seite lässt es sich mit „Jetzt einschalten“ bis zum nächsten Wechsel überstimmen.":
            "The time comes from the internet (Wi-Fi needed); without a time the light stays on. Outside the time window everything is dark – on the Live page “Turn on now” overrides this until the next change.",
        "Universum": "Universe", "Gerät": "Device", "Display ausschalten nach": "Turn display off after",
        "Wartung": "Maintenance",
        "Firmware-Update sowie Backup und Wiederherstellen der Einstellungen findest du auf der Seite":
            "Firmware update as well as backup and restore of the settings are on the page",

        // --- Other page headers ---
        "Head wählen, mit dem Joystick ausrichten und die Eckpunkte für die automatische Bewegung festlegen.":
            "Choose a head, aim it with the joystick and set the corner points for the automatic movement.",
        "Eigene Lauflichter malen: Zeile = Schritt, Spalte = Lampe. Sie erscheinen danach als Effekte auf der Live-Seite.":
            "Paint your own chases: row = step, column = lamp. They then appear as effects on the Live page.",
        "Zeigt live, was der Controller auf jedem Kanal sendet, und lässt einzelne Kanäle von Hand setzen.":
            "Shows live what the controller sends on every channel and lets you set single channels by hand.",
        "Update & Backup": "Update & backup",
        // --- Menu & general ---
        "Menü": "Menu", "Fertig": "Done",
        "Zum Ändern oder Löschen des WLANs fragt der Browser nach dem Update-Login (Benutzer „admin“ und Update-Passwort, bei eingeschaltetem Passwortschutz dessen Zugangsdaten). Über den Hotspot geht es ohne.":
            "To change or delete the Wi-Fi, the browser asks for the update login (user “admin” and the update password; with password protection on: its login). Not needed via the hotspot.",
        "Eigenes Lauflicht": "Custom chase", "✎ Malen …": "✎ Draw …",
        "Alle Lampen in der Grundfarbe.":
            "All lamps in the base color.",
        "Alle Lampen wechseln gemeinsam langsam durch alle Farben.":
            "All lamps slowly cycle through all colors together.",
        "Regenbogen, der über die Lampen wandert.":
            "A rainbow moving across the lamps.",
        "Welle zwischen zwei Farben (Rot/Grün oder Palettenfarbe 1 und 2).":
            "Wave between two colors (red/green or palette colors 1 and 2).",
        "Alle Lampen pulsieren gemeinsam (Rot oder Palettenfarben).":
            "All lamps pulse together (red or palette colors).",
        "Polarlicht: Blau-Grün-Welle über die Lampen.":
            "Northern lights: blue-green wave across the lamps.",
        "Meer: Blau-Türkis-Welle über die Lampen.":
            "Ocean: blue-turquoise wave across the lamps.",
        "Sonnenuntergang: warmes Rot-Orange, langsam schwankend.":
            "Sunset: warm red-orange, slowly drifting.",
        "Feuer: flackerndes Rot-Orange, jede Lampe für sich.":
            "Fire: flickering red-orange, each lamp on its own.",
        "Kerzenlicht: ruhiges warmes Flackern.":
            "Candlelight: calm warm flicker.",
        "Ein Licht läuft von Lampe zu Lampe (Rot oder Palettenfarben).":
            "A light runs from lamp to lamp (red or palette colors).",
        "Ein Licht läuft hin und her (Rot oder Palettenfarben).":
            "A light runs back and forth (red or palette colors).",
        "Alle Lampen wechseln im Takt gemeinsam auf eine zufällige Farbe.":
            "All lamps switch to one random color together on the beat.",
        "Jede Lampe wechselt im Takt auf eine eigene kräftige Farbe.":
            "Each lamp switches to its own strong color on the beat.",
        "Lichtorgel: Bass rot, Mitten grün, Höhen blau – je Lampe ein Band.":
            "Light organ: bass red, mids green, highs blue – one band per lamp.",
        "Alle Lampen leuchten bei jedem Kick hell auf und klingen ab.":
            "All lamps flash brightly on every kick and fade out.",
        "Grundfarbe gedimmt, bei jeder Snare ein weißer Blitz.":
            "Base color dimmed, a white flash on every snare.",
        "Die Bass-Lautstärke läuft als Welle von der ersten zur letzten Lampe.":
            "The bass volume runs as a wave from the first to the last lamp.",
        "Weißer Stroboskop-Blitz im Effekt-Tempo.":
            "White strobe flash at the effect speed.",
        "Kurzer, harter weißer Blitz im Effekt-Tempo.":
            "Short, hard white flash at the effect speed.",
        "Weiße Blitze zufällig verteilt auf die Lampen.":
            "White flashes randomly across the lamps.",
        "Funkeln: einzelne Lampen blitzen weiß auf und verglimmen.":
            "Sparkle: single lamps flash white and fade.",
        "Weiße Helligkeitswelle über die Lampen.":
            "White brightness wave across the lamps.",
        "Weißes Lauflicht von Lampe zu Lampe.":
            "White chase from lamp to lamp.",
        "Weißes Lauflicht hin und her.":
            "White chase back and forth.",
        "Weniger anzeigen": "Show less", "Alle 512 Kanäle anzeigen": "Show all 512 channels",
        "⚡ = Energie für die Auto-Show nach Musik (tippen: aus → ruhig → mittel → wild). ✕ löscht das Preset.":
            "⚡ = energy for the music-driven auto show (tap: off → calm → medium → wild). ✕ deletes the preset.",
        "WLAN": "Wi-Fi", "Lauflicht": "Chases", "Speichern": "Save", "Löschen": "Delete", "Testen": "Test",
        "Anzeigen": "Show", "Übernehmen": "Apply", "Pause": "Pause", "Weiter": "Resume", "aus": "off", "nie": "never",
        "Min": "min", "Name": "Name", "Typ": "Type", "Aktion": "Action", "Gruppe": "Group", "Funktion": "Function",
        "Benutzer": "User", "Passwort": "Password", "Port": "Port", "Topic": "Topic", "Rolle": "Role",
        "Verbunden": "Connected", "unverändert": "unchanged", "Lade …": "Loading …", "–": "–",
        "ESP32 DMX Controller": "ESP32 DMX Controller", "für": "for", "s": "s", "ms": "ms",
        "gedrückt halten": "hold", "Fehler": "Error", "Fehler beim Speichern.": "Error while saving.",
        "Fehler beim Löschen.": "Error while deleting.",
        "Anmeldung nötig: Benutzer „admin“ und das Update-Passwort (bei eingeschaltetem Passwortschutz dessen Zugangsdaten).":
            "Login required: user “admin” and the update password (with password protection on: its login).", "Verbindung abgebrochen.": "Connection lost.",
        "Keine Verbindung …": "No connection …",

        // --- Home page: status ---
        "Live Audio Status": "Live audio status", "Beat": "Beat", "Drop": "Drop", "BPM": "BPM",
        "PC-Steuerung aktiv (Art-Net/sACN) – Effekte pausiert": "PC control active (Art-Net/sACN) – effects paused",
        "Speichern im Controller fehlgeschlagen – wird automatisch erneut versucht. Bis dahin gehen Änderungen bei einem Neustart verloren.": "Saving on the controller failed – retrying automatically. Until then, changes are lost on a restart.",
        "Die Grundeinstellungen waren beschädigt und wurden zurückgesetzt. Presets, Cues, Lauflichter und WLAN sind erhalten – bitte Lampen prüfen oder ein Backup einspielen.": "The base settings were damaged and have been reset. Presets, cues, chases and Wi-Fi were kept – please check the lamps or restore a backup.",
        "Standby – keine Musik erkannt": "Standby – no music detected",
        "Zeitplan: Licht ist gerade aus": "Schedule: lights are currently off",
        "Darum ist es dunkel: Es sind noch keine Lampen angelegt.": "This is why it's dark: no lamps have been set up yet.",
        "Darum ist es dunkel: Blackout ist an – alle Lampen sind dunkel.": "This is why it's dark: blackout is on – all lamps are off.",
        "Darum ist es dunkel: Zeitplan: Licht ist gerade aus.": "This is why it's dark: schedule – lights are currently off.",
        "Darum ist es dunkel: Der Master-Regler steht auf 0.": "This is why it's dark: the master fader is at 0.",
        "Farbtest: Rot, Grün, Blau, Weiß, alles – je 1 s": "Color test: red, green, blue, white, all – 1 s each",
        "Farbtest: Rot → Grün → Blau → Weiß → alles (2×)": "Color test: red → green → blue → white → all (2×)",
        "Die Live-Daten kommen stockend an – das WLAN des Controllers ist schwach (Signal: Seite System).":
            "Live data is arriving in bursts – the controller's Wi-Fi is weak (signal: System page).",
        "Lampen anlegen": "Set up lamps", "Blackout aus": "Blackout off", "Master auf 100 %": "Master to 100 %", "Ausrasten": "Release",
        "Jetzt einschalten": "Turn on now", "TAP": "TAP", "BPM fest": "Lock BPM",
        "Sync: Master – sendet an andere Controller": "Sync: master – sending to other controllers",
        "Sync: Slave – folgt dem Master": "Sync: slave – following the master",
        "Sync: Slave – kein Master gefunden": "Sync: slave – no master found",

        // --- Effects, master, live buttons ---
        "Effekt-Bibliothek": "Effect library", "Master": "Master", "STROBE": "STROBE", "BLACKOUT": "BLACKOUT",
        "NEBEL": "FOG",
        "Noch keine Nebelmaschine eingerichtet.\nDen DMX-Kanal stellst du unter Lampen → Nebelmaschine ein.":
            "No fog machine set up yet.\nSet its DMX channel under Lamps → Fog machine.",

        // --- Presets ---
        "Presets": "Presets", "Name für aktuelle Einstellungen": "Name for current settings",
        "Speichert Effekt, Farbe, Speed und Master. Gleicher Name überschreibt.":
            "Saves effect, color, speed and master. Same name overwrites.",
        "Noch keine Presets gespeichert.": "No presets saved yet.", "Bitte einen Namen eingeben.": "Please enter a name.",
        "egal": "any", "ruhig": "calm", "mittel": "medium", "wild": "wild",

        // --- Base color, tempo ---
        "Grundfarbe": "Base color", "Tempo & Übergang": "Tempo & transition", "Effekt Speed": "Effect speed",
        "Intervall:": "Interval:", "Im Takt": "On beat", "½ Beat pro Schritt": "½ beat per step",
        "1 Beat pro Schritt": "1 beat per step", "2 Beats pro Schritt": "2 beats per step",
        "Übergang": "Transition", "Dauer:": "Duration:", "hart": "instant", "Breite": "Width",
        "(Chase, Bounce: leuchtende Lampen)": "(Chase, Bounce: lit lamps)", "Lampen:": "Lamps:",
        "Intensität": "Intensity", "(Flackern, Dichte, Wellenabstand, Blitzlänge, Nachleuchten)":
            "(flicker, density, wave spacing, flash length, afterglow)", "Wert:": "Value:",

        // --- Audio & drop ---
        "Audio & Drop": "Audio & drop", "Helligkeit folgt Lautstärke": "Brightness follows volume",
        "leicht": "light", "stark": "strong", "voll": "full", "Audio Noise Gate": "Audio noise gate",
        "Schwelle:": "Threshold:", "(% der eingemessenen Schwelle, 100 = eingemessen)":
            "(% of the calibrated threshold, 100 = calibrated)", "Mikrofon einmessen …": "Calibrate microphone …",
        "1. Musik aus, Raum ruhig:": "1. Music off, room quiet:", "Stille messen (3 s)": "Measure silence (3 s)",
        "2. Musik so laut wie auf der Party:": "2. Music as loud as at the party:",
        "Musik messen (8 s)": "Measure music (8 s)", "3.": "3.", "Messe … bitte warten": "Measuring … please wait",
        "Messung fertig.": "Measurement done.", "Bitte zuerst Stille und/oder Musik messen":
            "Please measure silence and/or music first",
        "Drop-Erkennung": "Drop detection", "Bei Drop:": "On drop:", "Strobe": "Strobe",
        "Weißer Blitz": "White flash", "Farbexplosion": "Color burst", "Preset aufrufen": "Recall preset",
        "Nebelstoß bei Drop": "Fog burst on drop",
        "Zuerst ein Preset speichern, das beim Drop aufgerufen werden soll.":
            "First save a preset to recall on drop.",

        // --- Palette, groups ---
        "Farbpalette": "Color palette", "Eigene Farben für Chase, Disco, Fade & Co.":
            "Own colors for chase, disco, fade & co.",
        "2 Farben": "2 colors", "3 Farben": "3 colors", "4 Farben": "4 colors", "5 Farben": "5 colors",
        "6 Farben": "6 colors", "7 Farben": "7 colors", "8 Farben": "8 colors", "Gruppen": "Groups",
        "Lampen ordnest du auf der Seite „Lampen“ einer Gruppe zu. Ohne eigenen Effekt folgt eine Gruppe dem Haupteffekt.":
            "Assign lamps to a group on the Lamps page. Without its own effect a group follows the main effect.",
        "eigener Effekt": "own effect",

        // --- Automation ---
        "Mikrofon & Standby": "Microphone & standby",
        "Auto-Show": "Auto show",
        "Die Schwelle trennt Musik von Raumgeräusch; Einmessen stellt sie passend zum Mikrofon ein. Ohne Musik geht der Controller nach der eingestellten Zeit in den Standby.":
            "The threshold separates music from room noise; calibrating sets it to suit the microphone. Without music the controller goes into standby after the set time.",
        "Auto-Show: Presets durchschalten alle": "Auto show: cycle presets every",
        "16 Beats": "16 beats", "32 Beats": "32 beats", "64 Beats": "64 beats", "128 Beats": "128 beats",
        "nach Musik-Energie": "by music energy", "Musik gerade:": "Music now:",
        ". Presets mit ⚡ als ruhig/mittel/wild markieren.": ". Mark presets with ⚡ as calm/medium/wild.",
        "Standby nach": "Standby after", "5 Min": "5 min", "10 Min": "10 min", "15 Min": "15 min",
        "30 Min": "30 min", "60 Min": "60 min", "ohne Musik:": "without music:", "nur dimmen (20 %)": "dim only (20 %)",

        // --- Cue list ---
        "Cue-Liste": "Cue list", "+ Cue": "+ Cue", "Liste speichern": "Save list", "Endlos wiederholen": "Loop",
        "▶ Start": "▶ Start", "⏭ Nächster": "⏭ Next", "■ Stopp": "■ Stop",
        "Jeder Cue ruft ein Preset auf und läuft die eingestellte Zeit. Start beendet die Auto-Show.":
            "Each cue recalls a preset and runs for the set time. Start ends the auto show.",
        "Noch keine Cues. Erst Presets speichern, dann hier mit „+ Cue“ hinzufügen.":
            "No cues yet. Save presets first, then add them here with “+ Cue”.",
        "Beats": "Beats", "Sek.": "sec.", "Bitte zuerst Presets speichern.": "Please save presets first.",
        "Maximal 32 Cues.": "Maximum 32 cues.", "Cue-Liste gespeichert.": "Cue list saved.",
        "Die Cue-Liste ist leer.": "The cue list is empty.",


        // --- Wi-Fi page ---
        "WLAN Konfiguration": "Wi-Fi configuration", "WLAN Netzwerke": "Wi-Fi networks",
        "Scanne nach verfügbaren Netzwerken in der Umgebung.": "Scan for available networks nearby.",
        "Netzwerke scannen": "Scan networks", "Suche läuft...": "Scanning...",
        "Scan wird durchgeführt...": "Scanning...", "Fehler beim Scannen.": "Error while scanning.",
        "Keine Netzwerke gefunden.": "No networks found.", "Verbindung herstellen": "Connect",
        "Netzwerkname (SSID)": "Network name (SSID)", "Netzwerk wählen oder tippen": "Choose or type a network",
        "Passwort eingeben": "Enter password", "Einstellungen speichern": "Save settings",
        "Gefahrenzone": "Danger zone",
        "Löscht die gespeicherten WLAN-Daten. Der Controller startet danach im Access-Point-Modus neu.":
            "Deletes the saved Wi-Fi credentials. The controller then restarts in access point mode.",
        "Gespeichertes WLAN löschen": "Delete saved Wi-Fi", "Bitte wählen Sie ein WLAN!": "Please choose a Wi-Fi network!",
        "Gespeichert! Controller startet neu.": "Saved! Controller is restarting.",
        "WLAN-Daten wirklich löschen? Der Controller ist danach nur noch über seinen eigenen Hotspot erreichbar.":
            "Really delete the Wi-Fi credentials? The controller will then only be reachable via its own hotspot.",
        "WLAN gelöscht! Der Controller startet jetzt neu.": "Wi-Fi deleted! The controller is restarting now.",
        "Zugang (Passwort)": "Access (password)", "Bedienung nur mit Passwort": "Require a password",
        "Passwort (mind. 4 Zeichen)": "Password (min. 4 characters)", "Zugang speichern": "Save access",
        "Schützt alle Seiten und Funktionen. Nach dem Einschalten fragt der Browser einmal nach Benutzer und Passwort. Update und Backup nutzen dann ebenfalls dieses Passwort.":
            "Protects all pages and functions. After enabling, the browser asks once for user and password. Update and backup then use this password too.",
        "Passwort vergessen?": "Forgot the password?",
        "Beim Einschalten des Controllers einen Tap-Taster (siehe „Anschlüsse (Pins)“, Werkseinstellung GPIO 14) gedrückt halten – dann ist der Passwortschutz wieder aus.":
            "Hold a tap button (see “Connections (pins)”, factory setting GPIO 14) while powering on the controller – this turns the password protection off.",
        "Das Passwort muss mindestens 4 Zeichen haben.": "The password must have at least 4 characters.",
        "Bitte zuerst ein Passwort eingeben.": "Please enter a password first.",
        "Passwortschutz ist an. Der Browser fragt gleich nach Benutzer und Passwort.":
            "Password protection is on. The browser will ask for user and password.",
        "Passwortschutz ist aus.": "Password protection is off.",
        "Update- und Hotspot-Passwort": "Update and hotspot password",
        "Update-Passwort (mind. 4 Zeichen)": "Update password (min. 4 characters)",
        "Hotspot-Passwort (8–63 Zeichen)": "Hotspot password (8–63 characters)",
        "Passwörter speichern": "Save passwords", "Werkseinstellung": "factory default",
        "Ab Werk: Update-Login admin / dmxupdate, Hotspot 12345678. Diese Passwörter stehen öffentlich im Quellcode – bitte ändern. Das Update-Passwort gilt auch für den Upload aus PlatformIO; das Hotspot-Passwort ab dem nächsten Start des Hotspots. Der Tap-Taster beim Einschalten setzt beide auf Werkseinstellung zurück.":
            "Factory defaults: update login admin / dmxupdate, hotspot 12345678. These passwords are public in the source code – please change them. The update password also applies to uploads from PlatformIO; the hotspot password from the next time the hotspot starts. Holding the tap button while powering on resets both to the factory defaults.",
        "Das Update-Passwort muss mindestens 4 Zeichen haben.": "The update password must have at least 4 characters.",
        "Das Hotspot-Passwort muss 8 bis 63 Zeichen haben.": "The hotspot password must have 8 to 63 characters.",
        "Bitte mindestens ein Passwort eingeben.": "Please enter at least one password.",
        "Passwörter gespeichert.": "Passwords saved.",
        "noch keins gesetzt": "none set yet", "kein Passwort": "no password",
        "Mehrere Controller synchron": "Synchronize several controllers",
        "Master (gibt den Takt vor)": "Master (sets the beat)", "Slave (folgt dem Master)": "Slave (follows the master)",
        "Per ESP-NOW (direkt von ESP zu ESP). Der Master sendet Beat, Tempo, Effekt, Farben, Palette, Blackout, Strobe und Drops; Slaves übernehmen das für ihre eigenen Lampen. Alle Controller müssen im":
            "Via ESP-NOW (directly from ESP to ESP). The master sends beat, tempo, effect, colors, palette, blackout, strobe and drops; slaves apply them to their own lamps. All controllers must be on the",
        "selben WLAN": "same Wi-Fi",
        "sein und die gleiche Gruppe haben. Fällt der Master aus, arbeitet ein Slave nach 1,5 s wieder selbstständig.":
            "and use the same group. If the master fails, a slave works on its own again after 1.5 s.",
        "MQTT / Home Assistant": "MQTT / Home Assistant", "MQTT verwenden": "Use MQTT",
        "Broker (IP/Name)": "Broker (IP/name)", "z. B. 192.168.178.10": "e.g. 192.168.178.10",
        "MQTT speichern": "Save MQTT", "Status:": "Status:",
        "Home Assistant findet den Controller automatisch (MQTT-Discovery): als Licht (an/aus = Blackout, Helligkeit = Master, Farbe, Effekte), Preset-Auswahl und BPM-Sensor. Voraussetzung ist ein MQTT-Broker, z. B. das Mosquitto-Add-on in Home Assistant.":
            "Home Assistant finds the controller automatically (MQTT discovery): as a light (on/off = blackout, brightness = master, color, effects), a preset selector and a BPM sensor. Requires an MQTT broker, e.g. the Mosquitto add-on in Home Assistant.",
        "MQTT gespeichert – der Controller verbindet sich neu.": "MQTT saved – the controller reconnects.",
        "verbunden ✓": "connected ✓", "nicht verbunden": "not connected",

        // --- DMX config ---
        "DMX Konfiguration": "DMX configuration", "Fixtures": "Fixtures", "Start": "Start",
        "Bereich (Belegt)": "Range (used)", "Fixture hinzufügen": "Add fixture", "Name (z.B. Spot 1)": "Name (e.g. Spot 1)",
        "+ Hinzufügen": "+ Add", "Finden": "Find", "Lampe blinkt 5 s": "Lamp flashes for 5 s",
        "Fixture-Typen": "Fixture types", "Kanäle": "Channels",
        "Offsets (Dim,R,G,B,W,Pan,Tilt | Gobo,Farbrad,Prisma,Fokus)": "Offsets (dim,R,G,B,W,pan,tilt | gobo,color wheel,prism,focus)",
        "Neuen Typ hinzufügen": "Add new type", "Vorlage:": "Template:",
        "Typische Kanalbelegungen – bitte mit der Anleitung deiner Lampe vergleichen und bei Bedarf anpassen. Offsets zählen ab 0.":
            "Typical channel layouts – please compare with your lamp's manual and adjust if needed. Offsets start at 0.",
        "– eigene Belegung –": "– custom layout –", "Typname": "Type name", "Dimmer": "Dimmer", "Pan": "Pan", "Tilt": "Tilt",
        "Gobo": "Gobo", "Farbrad": "Color wheel", "Prisma": "Prism", "Fokus": "Focus", "Typ hinzufügen": "Add type",
        "Offsets zählen ab 0 (erster Kanal des Geräts = 0). Leer lassen, wenn das Gerät den Kanal nicht hat.":
            "Offsets start at 0 (first channel of the device = 0). Leave empty if the device lacks the channel.",
        "Konfiguration speichern": "Save configuration", "Konfiguration LIVE übernommen!": "Configuration applied LIVE!",
        "Zuerst einen Fixture-Typ erstellen!": "Create a fixture type first!",
        "RGB, 3 Kanäle (R, G, B)": "RGB, 3 channels (R, G, B)", "RGBW, 4 Kanäle (R, G, B, W)": "RGBW, 4 channels (R, G, B, W)",
        "Dimmer + RGB, 4 Kanäle": "Dimmer + RGB, 4 channels", "RGB + Dimmer, 4 Kanäle": "RGB + dimmer, 4 channels",
        "Dimmer + RGBW, 5 Kanäle": "Dimmer + RGBW, 5 channels",
        "PAR 6 Kanäle (Dimmer, R, G, B, Strobe, Modus)": "PAR 6 channels (dimmer, R, G, B, strobe, mode)",
        "PAR 7 Kanäle (Dimmer, R, G, B, Strobe, Modus, Speed)": "PAR 7 channels (dimmer, R, G, B, strobe, mode, speed)",
        "PAR 7 Kanäle (Dimmer, R, G, B, W, Strobe, Modus)": "PAR 7 channels (dimmer, R, G, B, W, strobe, mode)",
        "PAR 8 Kanäle (Dimmer, R, G, B, W, Amber, UV, Strobe)": "PAR 8 channels (dimmer, R, G, B, W, amber, UV, strobe)",
        "Moving Head Spot 9 Kanäle (Pan, Tilt, Farbrad, Gobo, Strobe, Dimmer, Speed, Auto, Reset)":
            "Moving head spot 9 channels (pan, tilt, color wheel, gobo, strobe, dimmer, speed, auto, reset)",
        "Moving Head Spot 11 Kanäle (Pan, Tilt, Pan fein, Tilt fein, Speed, Farbrad, Gobo, Strobe, Dimmer, Prisma, Fokus)":
            "Moving head spot 11 channels (pan, tilt, pan fine, tilt fine, speed, color wheel, gobo, strobe, dimmer, prism, focus)",
        "Moving Head Wash 14 Kanäle (Pan, Pan fein, Tilt, Tilt fein, Speed, Dimmer, Strobe, R, G, B, W, …)":
            "Moving head wash 14 channels (pan, pan fine, tilt, tilt fine, speed, dimmer, strobe, R, G, B, W, …)",
        "PAR 5 Kanäle (Dimmer, R, G, B, Strobe)": "PAR 5 channels (dimmer, R, G, B, strobe)",
        "PAR 6 Kanäle (R, G, B, W, Amber, UV)": "PAR 6 channels (R, G, B, W, amber, UV)",
        "PAR 10 Kanäle (Dimmer, R, G, B, W, Amber, UV, Strobe, Modus, Speed)": "PAR 10 channels (dimmer, R, G, B, W, amber, UV, strobe, mode, speed)",
        "Moving Head Spot 8 Kanäle (Pan, Tilt, Farbrad, Gobo, Dimmer/Strobe, Speed, Auto, Reset)":
            "Moving head spot 8 channels (pan, tilt, color wheel, gobo, dimmer/strobe, speed, auto, reset)",
        "Moving Head Spot 13 Kanäle (Pan, Pan fein, Tilt, Tilt fein, Speed, Dimmer, Strobe, Farbrad, Gobo, Gobo-Rotation, Prisma, Fokus, Reset)":
            "Moving head spot 13 channels (pan, pan fine, tilt, tilt fine, speed, dimmer, strobe, color wheel, gobo, gobo rotation, prism, focus, reset)",
        "Mini Moving Head Wash 9 Kanäle (Pan, Tilt, Speed, Dimmer, R, G, B, W, Strobe)":
            "Mini moving head wash 9 channels (pan, tilt, speed, dimmer, R, G, B, W, strobe)",
        "Mini Moving Head Wash 11 Kanäle (Pan, Pan fein, Tilt, Tilt fein, Speed, Dimmer, Strobe, R, G, B, W)":
            "Mini moving head wash 11 channels (pan, pan fine, tilt, tilt fine, speed, dimmer, strobe, R, G, B, W)",
        "Moving Head Wash 13 Kanäle (Pan, Pan fein, Tilt, Tilt fein, Speed, Dimmer, Strobe, R, G, B, W, Farbmakro, Reset)":
            "Moving head wash 13 channels (pan, pan fine, tilt, tilt fine, speed, dimmer, strobe, R, G, B, W, color macro, reset)",
        "Moving Head Wash 14 Kanäle (Pan, Tilt, Pan fein, Tilt fein, Speed, Auto, Dimmer, R, G, B, W, …)":
            "Moving head wash 14 channels (pan, tilt, pan fine, tilt fine, speed, auto, dimmer, R, G, B, W, …)",
        "Moving Head Beam 16 Kanäle (Farbrad, Strobe, Dimmer, Gobo, Prisma, Prisma-Rotation, Effekt, Frost, Fokus, Pan, Pan fein, Tilt, Tilt fein, Speed, Reset, Lampe)":
            "Moving head beam 16 channels (color wheel, strobe, dimmer, gobo, prism, prism rotation, effect, frost, focus, pan, pan fine, tilt, tilt fine, speed, reset, lamp)",
        "Angelegte Typen": "Your types", "Vorlagen (wird als Typ angelegt)": "Templates (set up as a type)",
        "Nebelmaschine": "Fog machine", "DMX-Kanal": "DMX channel", "Stärke (0–255)": "Strength (0–255)",
        "Stoß bei Drop": "Burst on drop", "Automatisch alle": "Automatically every",
        "Kanal 0 = keine Nebelmaschine. Den Kanal nicht für eine Lampe verwenden. „Alle 0 Min“ = kein automatischer Nebel. Ob bei Drops genebelt wird, stellst du auf der Startseite ein. Der Nebelkanal wirkt unabhängig von Master und Blackout.":
            "Channel 0 = no fog machine. Do not use the channel for a lamp. “Every 0 min” = no automatic fog. Whether to fog on drops is set on the home page. The fog channel works independently of master and blackout.",
        "Zeitplan": "Schedule", "Licht nur zu bestimmten Zeiten": "Lights only at certain times", "an ab": "on from",
        "aus ab": "off from", "beim Einschalten": "when turning on", "– keins –": "– none –",
        "Uhrzeit des Controllers:": "Controller time:", "noch keine (kein Internet?)": "none yet (no internet?)",
        ". Die Zeit kommt aus dem Internet (WLAN nötig); ohne Uhrzeit bleibt das Licht an. Außerhalb der Zeit ist alles dunkel – auf der Startseite lässt es sich mit „Jetzt einschalten“ bis zum nächsten Wechsel überstimmen.":
            ". The time comes from the internet (Wi-Fi needed); without a time the lights stay on. Outside the time everything is dark – on the home page “Turn on now” overrides this until the next change.",
        "Display": "Display", "Ausschalten nach": "Turn off after", "ohne Musik und Bedienung": "without music or interaction",
        "Schützt das OLED vor dem Einbrennen. Nach der halben Zeit wird es gedimmt; Musik, Bedienung oder ein Taster wecken es wieder.":
            "Protects the OLED from burn-in. After half the time it is dimmed; music, interaction or a button wakes it up.",
        "Taster / Fußschalter": "Buttons / footswitch", "GPIO": "GPIO", "Strobe (halten)": "Strobe (hold)",
        "Blackout an/aus": "Blackout on/off", "Nebel (halten)": "Fog (hold)", "Tap-Tempo": "Tap tempo",
        "Nächstes Preset": "Next preset", "Vorheriges Preset": "Previous preset", "Blitz (halten)": "Flash (hold)",
        "Auto-Show an/aus": "Auto show on/off", "Taste (Tasten-Seite)": "Pad (Pads page)",
        "Anschlüsse (Pins)": "Connections (pins)",
        "An welchen GPIOs Mikrofon, DMX-Modul, Display und Taster hängen. Angeboten werden nur Pins, die beim ESP32 gefahrlos nutzbar sind. Speichern startet den Controller neu.":
            "Which GPIOs the microphone, DMX module, display and buttons are connected to. Only pins that are safe to use on the ESP32 are offered. Saving restarts the controller.",
        "Mikrofon (I2S)": "Microphone (I2S)", "DMX (RS485-Modul)": "DMX (RS485 module)", "keiner": "none",
        "Enable „keiner“ nur für Module, die die Senderichtung selbst umschalten. Beim MAX485 muss Enable (DE/RE) an einen Pin.":
            "Enable “none” only for modules that switch the direction by themselves. With a MAX485, Enable (DE/RE) must be on a pin.",
        "Display vorhanden": "Display present",
        "Ohne Display sind SDA und SCL frei, z. B. für Taster.": "Without a display, SDA and SCL are free, e.g. for buttons.",
        "+ Taster hinzufügen": "+ Add button", "Taster entfernen": "Remove button", "Pin": "Pin",
        "(nur Eingang, Pull-up nötig)": "(input only, pull-up needed)",
        "Jeden Taster zwischen GPIO und GND anschließen (keine Widerstände nötig). GPIO 34–39 haben keinen eingebauten Pull-up: dort einen Widerstand (z. B. 10 kΩ) nach 3,3 V ergänzen. Bei „Taste“ löst der Taster eine Taste der Seite":
            "Connect each button between GPIO and GND (no resistors needed). GPIO 34–39 have no built-in pull-up: add a resistor (e.g. 10 kΩ) to 3.3 V there. With “Pad” the button triggers a pad of the",
        "aus – Halte-Tasten wirken, solange er gedrückt ist.": "page – hold pads act while it is held down.",
        "Pins speichern": "Save pins", "Pins auf Werkseinstellung": "Reset pins to factory",
        "Kein Notausgang belegt – lege einen Tap-Taster an. Ohne Notausgang hilft bei vergessenem Passwort nur Neu-Aufspielen per USB mit Löschen aller Einstellungen.":
            "No emergency reset assigned – add a tap button. Without one, a forgotten password can only be fixed by reflashing via USB and erasing all settings.",
        "Der Controller startet neu, das Licht ist kurz aus. Pins speichern?":
            "The controller restarts, the lights go off briefly. Save pins?",
        "Alle Pins auf Werkseinstellung setzen? Der Controller startet neu, das Licht ist kurz aus.":
            "Reset all pins to factory settings? The controller restarts, the lights go off briefly.",
        "Ungültige Pin-Angaben": "Invalid pin settings", "Taster: ungültige Funktion": "Button: invalid function",
        "PC-Steuerung (Art-Net / sACN)": "PC control (Art-Net / sACN)",
        "Steuerung per Art-Net / sACN erlauben": "Allow control via Art-Net / sACN", "Universum:": "Universe:",
        "In der Lichtsoftware (z. B. QLC+) einen Art-Net- oder E1.31-Ausgang auf":
            "In the lighting software (e.g. QLC+) set an Art-Net or E1.31 output to",
        "diese IP": "this IP",
        "und das gleiche Universum einstellen. Solange Daten kommen, steuert der PC die Lampen (nur Blackout wirkt noch); 3 s nach dem letzten Paket übernehmen wieder die Effekte.":
            "and the same universe. While data arrives, the PC controls the lamps (only blackout still works); 3 s after the last packet the effects take over again.",
        "Universum 1 = Art-Net-Universum 0 bzw. sACN-Universum 1 (wie in QLC+ angezeigt).":
            "Universe 1 = Art-Net universe 0 or sACN universe 1 (as shown in QLC+).",

        // --- Moving head ---
        "MH Control Center": "MH control center", "Moving Head Setup": "Moving head setup",
        "-- Head auswählen --": "-- Select head --", "PUNKT A (Start)": "POINT A (start)", "PUNKT B (Ende)": "POINT B (end)",
        "MOTOR-TEST STARTEN": "START MOTOR TEST", "TEST LÄUFT... (STOPP)": "TEST RUNNING... (STOP)",
        "BPM AUTO START/STOP": "BPM AUTO START/STOP", "Bewegung bei BPM Auto (alle Heads)": "Movement with BPM auto (all heads)",
        "Kreis (springt im Takt)": "Circle (jumps on beat)", "Liegende Acht": "Figure eight",
        "Schwenk links/rechts": "Pan left/right", "Nicken hoch/runter": "Tilt up/down", "Zufällige Positionen": "Random positions",
        "Heads versetzt (Welle)": "Heads offset (wave)", "Positionen (alle Heads)": "Positions (all heads)",
        "Name, z. B. Bühne": "Name, e.g. stage",
        "Speichert die aktuelle Position aller Moving Heads. Anfahren schaltet BPM Auto für diese Heads aus.":
            "Saves the current position of all moving heads. Recalling turns off BPM auto for these heads.",
        "Noch keine Positionen gespeichert.": "No positions saved yet.", "Zusatzkanäle (gewählter Head)": "Extra channels (selected head)",
        "Bitte erst ein Gerät wählen!": "Please select a device first!", "Fehler beim Laden!": "Error while loading!",
        "Fehler beim Auswählen!": "Error while selecting!", "Fehler beim Senden!": "Error while sending!",
        "Bewegung gespeichert": "Movement saved", "Position gespeichert": "Position saved",
        "Test-Modus: Disco-Bewegung aktiv": "Test mode: disco movement active", "Test beendet.": "Test finished.",
        "BPM Auto AN": "BPM auto ON", "BPM Auto AUS": "BPM auto OFF", "Keine Moving Heads angelegt": "No moving heads set up",

        // --- Monitor ---
        "DMX Monitor": "DMX monitor", "DMX-Monitor": "DMX monitor", "Auslastung: …": "Load: …", "Rot": "Red", "Grün": "Green",
        "Blau": "Blue", "Weiß": "White", "Pan/Tilt": "Pan/tilt", "Gobo/Farbrad/Prisma/Fokus": "Gobo/color wheel/prism/focus",
        "sonstige": "other", "Weitere Kanäle": "Further channels", "ohne Fixture (z. B. von Art-Net)": "without fixture (e.g. from Art-Net)",
        "Kanaltest": "Channel test", "Ab Kanal": "From channel", "Alle zurücksetzen": "Reset all",
        "Setzt einzelne DMX-Kanäle von Hand – gut, um eine neue Lampe auszuprobieren, bevor ihr Typ angelegt ist. Die Werte haben Vorrang vor den Effekten und enden 2 Minuten nach der letzten Änderung oder mit „Alle zurücksetzen“.":
            "Sets individual DMX channels by hand – handy for trying out a new lamp before its type exists. The values override the effects and end 2 minutes after the last change or with “Reset all”.",

        // --- Chases ---
        // --- Pads page ---
        "Tasten": "Pads",
        "Ein Tipper für Licht und Raumlicht. Halte-Tasten (⏺) wirken nur, solange du drückst.":
            "One tap for the lights and the room light. Hold pads (⏺) only act while you press them.",
        "Licht wird gerade von außen gesteuert (Sync/PC) – Tasten schalten nur das Raumlicht.":
            "The lights are currently controlled from outside (sync/PC) – pads only switch the room light.",
        "Licht wird gerade von außen gesteuert (Sync/PC) – nur das Raumlicht wurde geschaltet":
            "The lights are currently controlled from outside (sync/PC) – only the room light was switched",
        "Raumlicht:": "Room light:", "Raumlicht": "Room light", "noch nichts gesendet": "nothing sent yet",
        "zuletzt": "last", "zuletzt Aus": "last off",
        "MQTT verbunden": "MQTT connected", "MQTT nicht verbunden": "MQTT not connected",
        "Taste antippen, um sie zu belegen.": "Tap a pad to set it up.", "Taste": "Pad",
        "Farbe": "Color", "Licht-Aktion": "Light action", "keine": "none", "Effekt": "Effect",
        "Blackout": "Blackout", "Blitz (weiß)": "Flash (white)", "Auto-Show an/aus": "Auto show on/off",
        "Lichtfarbe": "Light color", "Verhalten": "Behavior", "Einrasten": "Latch", "Halten": "Hold",
        "nicht ändern": "don't change", "Aus": "Off", "dimmen auf …": "dim to …", "Helligkeit": "Brightness", "setzen auf …": "set to …", "Wert": "Value",
        "Taste leeren": "Clear pad", "Schließen": "Close", "(fehlt)": "(missing)",
        "Raumlicht in Home Assistant einrichten": "Set up the room light in Home Assistant",
        "Der Controller sendet beim Drücken einer Taste mit Raumlicht-Wert per MQTT {\"brightness\": N} (0 = Aus); beim ersten Dimmen merkt sich Home Assistant vorher den Zustand der Lampen. Erneutes Antippen der leuchtenden Taste (oder Loslassen einer Halte-Taste) sendet {\"restore\": true} und stellt diesen Zustand wieder her. Diese Automation in Home Assistant einfügen (Einstellungen → Automationen → Neue Automation → ⋮ → In YAML bearbeiten) und light.wohnzimmer durch die eigenen Lampen ersetzen. Belegte Einrast-Tasten erscheinen in Home Assistant außerdem als Knöpfe.":
            "When a pad with a room light value is pressed, the controller sends {\"brightness\": N} via MQTT (0 = off); before the first dimming Home Assistant remembers the state of the lamps. Tapping the lit pad again (or releasing a hold pad) sends {\"restore\": true} and brings that state back. Paste this automation into Home Assistant (Settings → Automations → New automation → ⋮ → Edit in YAML) and replace light.wohnzimmer with your own lamps. Latched pads that are set up also appear in Home Assistant as buttons.",
        "wiederhergestellt": "restored",
        "Drop an": "Drop on", "Drop aus": "Drop off", "an": "on",
        "Die Tasten wurden inzwischen geändert – bitte neu laden": "The pads were changed in the meantime – please reload",
        "Die Tasten wurden inzwischen auf einem anderen Gerät geändert. Neu laden? (Deine Eingaben für diese Taste gehen verloren)":
            "The pads were changed on another device in the meantime. Reload? (Your input for this pad is lost)",
        "Diese Taste ist frei oder eine Halte-Taste": "This pad is free or a hold pad",
        "Diese Taste ist frei oder keine Halte-Taste": "This pad is free or not a hold pad",
        "Die Cue-Liste ist leer": "The cue list is empty",
        "Diese Taste wurde inzwischen auf einem anderen Gerät geändert. Trotzdem überschreiben?":
            "This pad was changed on another device in the meantime. Overwrite anyway?",
        "Licht wird gerade von außen gesteuert (Sync/PC) – Taste nicht ausgeführt":
            "The lights are currently controlled from outside (sync/PC) – pad not executed", "Ungültige Taste": "Invalid pad",

        "Lauflicht-Editor": "Chase editor", "Eigene Lauflichter": "Own chases", "Name, z. B. Polizei": "Name, e.g. police",
        "Lampen": "Lamps", "Schritte": "Steps", "weich überblenden": "smooth crossfade", "Pinsel:": "Brush:",
        "Zeile = Schritt, Spalte = Lampe. Tippen oder darüberwischen malt mit dem Pinsel. Gibt es mehr Lampen als Spalten, wiederholt sich das Muster. Tempo: Speed-Regler bzw. „Im Takt“.":
            "Row = step, column = lamp. Tap or swipe to paint with the brush. With more lamps than columns the pattern repeats. Tempo: speed slider or “On beat”.",
        "Lauflicht-Muster": "Chase pattern", "Alles schwarz": "All black", "Dieses Lauflicht löschen?": "Delete this chase?",
        "Fehler beim Speichern": "Error while saving",

        // --- Update / backup ---
        "Update - ESP32 DMX Controller": "Update - ESP32 DMX Controller", "Firmware": "Firmware",
        "Datei: .pio/build/esp32dev/firmware.bin": "File: .pio/build/esp32dev/firmware.bin", "Firmware hochladen": "Upload firmware",
        "Dateisystem (Web-Oberfläche)": "File system (web interface)",
        "Datei: .pio/build/esp32dev/littlefs.bin (erstellen mit \"Build Filesystem Image\"). Deine Einstellungen (Fixtures, WLAN) bleiben erhalten.":
            "File: .pio/build/esp32dev/littlefs.bin (create with \"Build Filesystem Image\"). Your settings (fixtures, Wi-Fi) are kept.",
        "Dateisystem hochladen": "Upload file system", "Einstellungen sichern": "Back up settings",
        "Fixtures, Typen, Presets und alle Einstellungen als Datei. Das WLAN-Passwort ist nicht enthalten und bleibt beim Wiederherstellen erhalten.":
            "Fixtures, types, presets and all settings as a file. The Wi-Fi password is not included and is kept when restoring.",
        "Backup herunterladen": "Download backup", "Backup wiederherstellen": "Restore backup",
        "Vor jedem Update automatisch ein Backup herunterladen": "Automatically download a backup before every update",
        "Backup wird heruntergeladen …": "Downloading backup …", "Abgebrochen.": "Cancelled.",
        "Das Backup hat nicht geklappt. Trotzdem ohne Backup aktualisieren?": "The backup failed. Update anyway without a backup?",
        "Bitte zuerst eine .bin-Datei wählen.": "Please choose a .bin file first.",
        "Bitte zuerst eine Backup-Datei wählen.": "Please choose a backup file first.",
        "Alle aktuellen Einstellungen durch das Backup ersetzen?": "Replace all current settings with the backup?",
        "Backup wiederhergestellt. Neustart … die Seite lädt gleich neu.": "Backup restored. Restarting … the page reloads shortly.",
        "Update erfolgreich. Neustart … die Seite lädt gleich neu.": "Update successful. Restarting … the page reloads shortly.",

        // --- Version / update from GitHub ---
        "Version": "Version", "Oberfläche": "Web UI", "· Oberfläche": "· web UI", "Installiert: Firmware": "Installed: firmware",
        "Installieren": "Install",
        "Update von GitHub": "Update from GitHub", "Nach Updates suchen": "Check for updates",
        "Zum Update": "Go to update", "Firmware-Datei hochladen": "Upload firmware file",
        "Suche auf GitHub …": "Checking GitHub …", "Update von GitHub läuft …": "Update from GitHub running …",
        "Verbinde mit GitHub …": "Connecting to GitHub …", "Fertig. Neustart …": "Done. Restarting …",
        "unbekannt": "unknown",
        "Firmware und Oberfläche haben unterschiedliche Versionen.": "Firmware and web UI have different versions.",
        "Firmware und Oberfläche haben unterschiedliche Versionen – auf der Seite": "Firmware and web UI have different versions – update both on the page",
        "beide aktualisieren.": ".",
        "Der Controller lädt Firmware und Oberfläche selbst von GitHub (Internet nötig). Während des Updates stehen Licht und Musik etwa eine Minute still.":
            "The controller downloads firmware and web UI from GitHub itself (needs internet). During the update light and music stop for about a minute.",
        "Updates (auch direkt von GitHub) sowie Backup und Wiederherstellen der Einstellungen:":
            "Updates (also directly from GitHub) as well as backup and restore of the settings:",

        // --- Messages from the GitHub update ---
        "Auf GitHub gibt es noch kein Release": "There is no release on GitHub yet",
        "Verbindung zu GitHub nicht möglich": "Cannot connect to GitHub",
        "Kein Internet: der Controller ist nicht mit einem WLAN verbunden": "No internet: the controller is not connected to a Wi-Fi network",
        "Im neuesten Release fehlt die Datei *-firmware.bin": "The newest release has no *-firmware.bin file",
        "Läuft bereits": "Already running",
        "Neustart in den Update-Modus …": "Restarting into update mode …",
        "Neustart in den Update-Modus": "Restarting into update mode",
        "Update-Modus: verbinde mit GitHub …": "Update mode: connecting to GitHub …",
        "Der Controller meldet sich nicht mehr. Bitte die Seite neu laden.": "The controller does not answer anymore. Please reload the page.",
        "Neuestes Release installieren": "Install newest release",
        "Letzter Neustart: Absturz.": "Last restart: crash.",
        "Letzter Neustart: Watchdog (Programm hing).": "Last restart: watchdog (program hung).",
        "Letzter Neustart: Spannungseinbruch (Netzteil zu schwach?).": "Last restart: voltage drop (power supply too weak?).",
        "Eine neu aufgespielte Firmware ist nicht gestartet – der Controller läuft mit der vorherigen weiter.":
            "A newly installed firmware did not start – the controller keeps running the previous one.",
        "Dein Browser erreicht GitHub nicht. Der Controller kann das neueste Release trotzdem selbst laden, wenn er Internet hat.":
            "Your browser cannot reach GitHub. The controller can still download the newest release itself if it has internet.",
        "Dein Browser erreicht GitHub nicht. Auf der Seite Update kann der Controller selbst das neueste Release laden.":
            "Your browser cannot reach GitHub. On the Update page the controller can download the newest release itself.",

        // --- Messages from the controller ---
        "Name fehlt oder ist zu lang": "Name missing or too long", "Body zu groß": "Request too large",
        "Kein Speicher": "Out of memory", "Datei ist kein gültiges JSON": "File is not valid JSON",
        "Datei ist kein Backup dieses Controllers": "File is not a backup of this controller",
        "Speichern fehlgeschlagen": "Saving failed", "Ungültige SSID": "Invalid SSID", "JSON Error": "JSON error"
    };

    // Texts with inserted values
    const PIN_NAMES = n => n.replace(/^Mikrofon /, "Microphone ").replace(/^Taster (\d+)$/, "Button $1");
    const PATTERNS = [
        // System page: pins (controller messages and the page's own)
        [/^GPIO (\d+) ist doppelt belegt \((.*) und (.*)\)$/, (m, p, a, b) => `GPIO ${p} is used twice (${PIN_NAMES(a)} and ${PIN_NAMES(b)})`],
        [/^GPIO (\d+) ist doppelt belegt$/, "GPIO $1 is used twice"],
        [/^(.*): GPIO (\d+) kann nur Eingang \(nur Mikrofon SD oder Taster\)$/, (m, a, p) => `${PIN_NAMES(a)}: GPIO ${p} is input only (only microphone SD or buttons)`],
        [/^(.*): GPIO (\d+) ist nicht erlaubt$/, (m, a, p) => `${PIN_NAMES(a)}: GPIO ${p} is not allowed`],
        [/^(.*): kein Pin gewählt$/, (m, a) => `${PIN_NAMES(a)}: no pin selected`],
        [/^Notausgang \(Passwort vergessen\): beim Einschalten GPIO (.*) gedrückt halten$/,
         "Emergency reset (forgotten password): hold GPIO $1 while powering on"],
        // Lamps & DMX page: problems, map tooltips, form checks
        [/^(.*): Typ „(.*)“ fehlt$/, '$1: type "$2" is missing'],
        [/^(.*): endet bei Kanal (\d+) \(max\. 512\)$/, "$1: ends at channel $2 (max. 512)"],
        [/^(.*) und (.*) überschneiden sich \(Kanal (.*)\)$/, "$1 and $2 overlap (channel $3)"],
        [/^Nebelkanal (\d+) liegt in (.*)$/, "Fog channel $1 lies inside $2"],
        [/^Name „(.*)“ kommt mehrfach vor – .*$/, 'Name "$1" is used more than once – moving head settings are matched by name'],
        [/^Kanal (\d+): frei$/, "Channel $1: free"],
        [/^Preset „(.*)“ fehlt$/, 'Preset "$1" is missing'],
        [/^Backup fehlgeschlagen \((\d+)\)$/, "Backup failed ($1)"],
        [/^Verbunden mit (.*) \(Kanal (\d+), (.*)\) – Signal (-?\d+) dBm \((gut|mittel|schwach)\)$/,
         (m, s, c, b, r, q) => `Connected to ${s} (channel ${c}, ${b}) – signal ${r} dBm (${{gut: "good", mittel: "fair", schwach: "weak"}[q]})`],
        // Live page: why is it dark?
        [/^Darum ist es dunkel: Zeitplan: Licht erst ab (.*) Uhr\.$/, "This is why it's dark: schedule – lights only from $1."],
        [/^Hinweis: Der Master-Regler steht nur auf (\d+) %\.$/, "Note: the master fader is only at $1 %."],
        [/^Hinweis: Taste „(.*)“ ist aktiv\.$/, "Note: pad “$1” is active."],
        [/^Hinweis: Tasten aktiv: (.*)\.$/, "Note: active pads: $1."],
        [/^Kanal (\d+): Nebelmaschine$/, "Channel $1: fog machine"],
        [/^Kanal (\d+): (.*) – (\S+)$/, (m, c, n, f) => `Channel ${c}: ${n} – ${tr(f)}`],
        [/^Kanal (\d+): (.*)$/, "Channel $1: $2"],
        [/^(\S+): Kanal muss zwischen 1 und (\d+) liegen\.$/, (m, f, n) => `${tr(f)}: channel must be between 1 and ${n}.`],
        [/^Kanal (\d+) ist doppelt belegt \((\S+) und (\S+)\)\.$/, (m, c, a, b) => `Channel ${c} is used twice (${tr(a)} and ${tr(b)}).`],
        [/^Den Typ „(.*)“ gibt es schon\. Überschreiben\?$/, 'Type "$1" already exists. Overwrite?'],
        [/^Der Typ „(.*)“ wird noch von (\d+) Lampe\(n\) benutzt\.$/, 'Type "$1" is still used by $2 lamp(s).'],
        [/^läuft – Cue (\d+) von (\d+)$/, "running – cue $1 of $2"],
        [/^1 Lampe$/, "1 lamp"],
        [/^(\d+) Lampen$/, "$1 lamps"],
        [/^Kanal (\d+)$/, "Channel $1"],
        [/^Gruppe (\d+)$/, "Group $1"],
        [/^Platz (\d+): \(frei\)$/, "Slot $1: (free)"],
        [/^Platz (\d+): (.*)$/, "Slot $1: $2"],
        [/^(.*) · Kanal (\d+)–(\d+)$/, "$1 · channel $2–$3"],
        [/^(\d+) Kanäle werden gesendet · (.*)$/, "$1 channels being sent · $2"],
        [/^Hochladen … (\d+) %$/, "Uploading … $1 %"],
        [/^Neue Version verfügbar: (.*)$/, "New version available: $1"],
        [/^Aktuell – neuestes Release ist (.*)\.$/, "Up to date – newest release is $1."],
        [/^(.*) erneut installieren$/, "Reinstall $1"],
        [/^(.*) installieren$/, "Install $1"],
        [/^(Firmware|Oberfläche) wird geladen … (\d+) %$/, (m, w, p) => (w === "Firmware" ? "Firmware" : "Web UI") + " downloading … " + p + " %"],
        [/^Neustart … \((\d+)\)$/, "Restarting … ($1)"],
        [/^Update auf (.*) erfolgreich\.$/, "Update to $1 successful."],
        [/^Der Controller läuft wieder, aber mit (.*) statt (.*)\.$/, "The controller is back, but runs $1 instead of $2."],
        [/^(.*) von GitHub installieren\? .*$/, (m, v) => "Install " + (v === "Neuestes Release" ? "the newest release" : v) + " from GitHub? Light and music stop briefly, then the controller restarts."],
        [/^GitHub nicht erreichbar \((.*)\)$/, "GitHub not reachable ($1)"],
        [/^Zu wenig Speicher \(RAM-Block (\d+) KB\)$/, "Not enough memory (RAM block $1 KB)"],
        [/^(.*) – neuer Versuch …$/, (m, x) => tr(x) + " – retrying …"],
        [/^Update fehlgeschlagen: (.*)$/, (m, x) => "Update failed: " + tr(x)],
        [/^Das letzte Update ist fehlgeschlagen: (.*)$/, (m, x) => "The last update failed: " + tr(x)],
        [/^Update beendet – der Controller läuft mit (.*)\.$/, "Update finished – the controller runs $1."],
        [/^GitHub antwortet mit Fehler (\d+)$/, "GitHub answers with error $1"],
        [/^Antwort von GitHub unlesbar \((.*)\)$/, "Unreadable answer from GitHub ($1)"],
        [/^(Firmware|Oberfläche)(:| schreiben:| prüfen:) (.*)$/, (m, w, k, x) => (w === "Firmware" ? "Firmware" : "Web UI") +
            ({":": ":", " schreiben:": " write:", " prüfen:": " check:"}[k]) + " " + x
            .replace(/^Download fehlgeschlagen/, "download failed").replace(/^Verbindung abgebrochen bei/, "connection lost at")
            .replace(/^Größe unbekannt$/, "size unknown").replace(/^ungültige Adresse$/, "invalid address")],
        [/^Das Dateisystem im Release \((\d+) KB\) passt nicht zur Speicheraufteilung \((\d+) KB\)$/,
         "The file system in the release ($1 KB) does not match the partition layout ($2 KB)"],
        [/^Fehler: (.*)$/, (m, x) => "Error: " + tr(x)],
        [/^Gespeichert – erscheint als ★ (.*) in der Effekt-Bibliothek\.$/, "Saved – appears as ★ $1 in the effect library."],
        [/^Befehl gesendet: (.*)$/, "Command sent: $1"],
        [/^(.*): BPM Auto AN$/, "$1: BPM auto ON"],
        [/^(.*): BPM Auto AUS$/, "$1: BPM auto OFF"],
        [/^Energie: (\S+) \(tippen zum Ändern\)$/, (m, x) => "Energy: " + tr(x) + " (tap to change)"],
        [/^Preset "(.*)" löschen\?$/, 'Delete preset "$1"?'],
        [/^Position "(.*)" löschen\?$/, 'Delete position "$1"?'],
        [/^⚠ Position „(.*)“: (.*) gehörte mehreren Lampen mit gleichem Namen – Moving Heads ausrichten und die Position neu speichern\.$/,
         "⚠ Position “$1”: $2 belonged to several lamps with the same name – aim the moving heads and save the position again."],
        [/^Maximal (\d+) Presets$/, "Maximum $1 presets"],
        [/^Maximal (\d+) Positionen$/, "Maximum $1 positions"],
        [/^Eingemessen \((.*)\)$/, (m, x) => "Calibrated (" + x.replace("Stille", "silence").replace("Musik", "music") + ")"],
        [/^Eingemessen$/, "Calibrated"],
        [/^(.*) \(fehlt\)$/, "$1 (missing)"],
        [/^Position: (.*)$/, "Position: $1"],
        [/^(\d+(?:,\d+)?) s$/, (m, x) => x.replace(",", ".") + " s"],
        // Load line on the monitor page
        [/^(Core 0 – Audio:.*)$/, (m, s) => s.replace(" pro Schritt von ", " per step of ").replace("Display:", "display:")
            .replace("Effekte:", "effects:").replace("Bilder/s", "frames/s").replace("senden", "to send")
            .replace("RAM frei:", "RAM free:")]
    ];

    // Normalize keys like the looked-up texts (spaces/line breaks → one space),
    // line breaks in the translation are kept
    const DICT = {};
    for (const k of Object.keys(EN)) DICT[k.replace(/\s+/g, " ").trim()] = EN[k];

    function getLang() {
        try {
            const l = localStorage.getItem("lang");
            if (l === "de" || l === "en") return l;
        } catch (e) {}
        return (navigator.language || "de").toLowerCase().startsWith("de") ? "de" : "en";
    }
    const LANG = getLang();
    window.LANG = LANG;

    // Translate one (trimmed) text; unknown texts stay unchanged
    function tr(text) {
        const key = text.replace(/\s+/g, " ").trim();
        if (!key) return text;
        if (Object.prototype.hasOwnProperty.call(DICT, key)) return DICT[key];
        for (const [re, rep] of PATTERNS) {
            if (re.test(key)) return key.replace(re, rep);
        }
        return text;
    }

    // For scripts: t("…") returns the translation (the original text in German)
    window.t = s => (LANG === "en" && s != null) ? keepSpaces(String(s)) : s;

    function keepSpaces(s) {
        const out = tr(s);
        if (out === s) return s;
        const lead = s.match(/^\s*/)[0], trail = s.match(/\s*$/)[0];
        return lead + out + trail;
    }

    // Names the user typed (presets, lamps, positions …) are marked with data-noi18n
    function userText(node) {
        const el = node.nodeType === 1 ? node : node.parentElement;
        return !!(el && el.closest && el.closest("[data-noi18n]"));
    }

    function translateNode(node) {
        if (userText(node)) return;
        if (node.nodeType === 3) {
            const v = keepSpaces(node.nodeValue);
            if (v !== node.nodeValue) node.nodeValue = v;
            return;
        }
        if (node.nodeType !== 1 || node.tagName === "SCRIPT" || node.tagName === "STYLE") return;
        for (const a of ["placeholder", "title", "alt", "aria-label"]) {
            if (node.hasAttribute(a)) {
                const v = keepSpaces(node.getAttribute(a));
                if (v !== node.getAttribute(a)) node.setAttribute(a, v);
            }
        }
        node.childNodes.forEach(translateNode);
    }

    // DE | EN switch on the right of the nav bar
    function addSwitch() {
        const nav = document.querySelector(".nav");
        if (!nav) return;
        const sw = document.createElement("span");
        sw.className = "lang-switch";
        ["de", "en"].forEach((l, i) => {
            if (i) sw.appendChild(document.createTextNode(" | "));
            const a = document.createElement("a");
            a.href = "#";
            a.textContent = l.toUpperCase();
            if (l === LANG) a.className = "active";
            a.onclick = e => {
                e.preventDefault();
                try { localStorage.setItem("lang", l); } catch (err) {}
                // Also report it to the controller (display language), then reload
                fetch("/api/settings?lang=" + l).catch(() => {}).finally(() => location.reload());
            };
            sw.appendChild(a);
        });
        nav.appendChild(sw);
    }

    function start() {
        document.documentElement.lang = LANG;
        addSwitch();
        if (LANG !== "en") return;
        document.title = keepSpaces(document.title);
        translateNode(document.body);
        new MutationObserver(muts => {
            for (const m of muts) {
                if (m.type === "characterData") translateNode(m.target);
                m.addedNodes.forEach(translateNode);
            }
        }).observe(document.body, { childList: true, subtree: true, characterData: true });
    }

    if (LANG === "en") {
        const _alert = window.alert.bind(window), _confirm = window.confirm.bind(window);
        window.alert = m => _alert(window.t(m));
        window.confirm = m => _confirm(window.t(m));
    }

    if (document.readyState === "loading") document.addEventListener("DOMContentLoaded", start);
    else start();
})();
