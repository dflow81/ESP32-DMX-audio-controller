#!/usr/bin/env python3
"""Gerätetests für die Tasten-Seite (laufen gegen den echten Controller).

Aufruf:  python3 tools/test_pads.py [testname ...]     (ohne Namen: alle)
Umgebung: DMX_HOST (Standard 192.168.178.163),
          DMX_ADMIN_PASS (Update-Passwort, Standard Werkseinstellung; für die Speicher-Tests)

Jeder Test stellt danach die vorherige Belegung wieder her. Die Belegung vor dem ersten Test
steht außerdem in tools/.pads_before_test.json: Bricht ein Lauf ab (Controller ohne Strom,
Strg+C), stellt der nächste Lauf sie zuerst wieder her.
"""
import json
import os
import socket
import struct
import subprocess
import sys
import time
import urllib.error
import urllib.request

HOST = os.environ.get("DMX_HOST", "192.168.178.163")
BASE = "http://" + HOST
ADMIN_PASS = os.environ.get("DMX_ADMIN_PASS", "dmxupdate")


class Skip(Exception):
    pass


def req(path, body=None, method=None):
    """Gibt (status, text) zurück, ohne bei 4xx eine Ausnahme zu werfen."""
    data = None if body is None else json.dumps(body).encode()
    r = urllib.request.Request(BASE + path, data=data, method=method or ("POST" if data else "GET"))
    r.add_header("X-DMX", "1")
    if data:
        r.add_header("Content-Type", "application/json")
    try:
        with urllib.request.urlopen(r, timeout=8) as resp:
            return resp.status, resp.read().decode()
    except urllib.error.HTTPError as e:
        return e.code, e.read().decode()


def jget(path):
    st, txt = req(path)
    assert st == 200, f"{path} → {st} {txt}"
    return json.loads(txt)


def pads():
    return jget("/api/pads")


def save(pad_list, rev):
    return req("/api/savePads", {"pads": pad_list, "rev": rev})


def empty_pad():
    return {"name": "", "color": "#4fc3f7", "hold": False, "act": "none", "param": "", "room": -1, "drop": -1,
            "master": -1}


SAFE_FILE = os.path.join(os.path.dirname(os.path.abspath(__file__)), ".pads_before_test.json")


def protect_pads():
    """Vor dem Lauf: eine liegengebliebene Sicherung (abgebrochener Lauf) zurückspielen,
    sonst die jetzige Belegung sichern."""
    if os.path.exists(SAFE_FILE):
        saved = json.load(open(SAFE_FILE))
        st, txt = save(saved, pads()["rev"])
        assert st == 200, f"Sicherung zurückspielen → {st} {txt}"
        print("Belegung aus abgebrochenem Lauf wiederhergestellt")
    else:
        json.dump(pads()["pads"], open(SAFE_FILE, "w"))


def unprotect_pads():
    """Nach dem Lauf: Belegung prüfen und die Sicherung entfernen."""
    saved = json.load(open(SAFE_FILE))
    if pads()["pads"] != saved:
        save(saved, pads()["rev"])
    os.remove(SAFE_FILE)


def with_pads(changes):
    """Speichert eine Belegung mit den angegebenen Tasten {index: pad} (Rest leer)."""
    cur = pads()
    lst = [empty_pad() for _ in range(16)]
    for i, p in changes.items():
        e = empty_pad()
        e.update(p)
        lst[i] = e
    st, txt = save(lst, cur["rev"])
    assert st == 200, f"savePads → {st} {txt}"
    return lst


class Restore:
    """Merkt sich Belegung und Lichtzustand und stellt beides am Ende wieder her."""

    def __enter__(self):
        d = pads()
        self.pads = d["pads"]
        self.status = jget("/api/status")
        self.cfg = jget("/api/getConfig")
        return self

    def __exit__(self, *exc):
        d = pads()
        if d["pads"] != self.pads:
            save(self.pads, d["rev"])
        req("/api/blackout?on=0")
        req("/api/cue?action=stop")
        if self.status.get("preset", -1) is not None and self.status.get("preset", -1) >= 0:
            req(f"/api/loadPreset?id={self.status['preset']}")
        else:
            req("/api/setColor?hex=" + urllib.request.quote(self.cfg.get("color", "#ff0000")))
            req("/api/setEffect?name=" + urllib.request.quote(self.cfg.get("effect", "static")))
        req(f"/api/setMaster?value={self.status['master']}")
        req("/api/settings?autoShow=" + ("1" if self.cfg.get("autoShow") else "0"))
        return False


def restart_device():
    """Neustart über USB mit esptool. -hupcl: Schließen des Ports zieht die Leitungen nicht,
    sonst bleibt der ESP32 manchmal im Flash-Modus hängen."""
    subprocess.run(["stty", "-F", "/dev/ttyUSB0", "-hupcl"], check=True)
    subprocess.run([os.path.expanduser("~/.platformio/penv/bin/python"),
                    os.path.expanduser("~/.platformio/packages/tool-esptoolpy/esptool.py"),
                    "--port", "/dev/ttyUSB0", "--after", "hard_reset", "read_mac"],
                   check=True, capture_output=True)


def wait_device(timeout=90):
    t0 = time.time()
    while time.time() - t0 < timeout:
        try:
            if req("/api/version")[0] == 200:
                return
        except Exception:
            pass
        time.sleep(1)
    raise AssertionError("Controller kommt nicht zurück")


# ---------------- Task 1 ----------------

def t_get_empty():
    d = pads()
    assert len(d["pads"]) == 16, len(d["pads"])
    for p in d["pads"]:
        for k in ("name", "color", "hold", "act", "param", "room", "drop"):
            assert k in p, f"Feld {k} fehlt"
    assert isinstance(d["rev"], int)


def t_drop_toggle():
    """Drop-Erkennung: Zustand steht in /api/pads und folgt /api/setDrop."""
    before = pads()["dropEnabled"]
    try:
        for on in (False, True):
            st, _ = req(f"/api/setDrop?on={int(on)}")
            assert st == 200, st
            assert pads()["dropEnabled"] is on, f"dropEnabled sollte {on} sein"
    finally:
        req(f"/api/setDrop?on={int(before)}")


PARTY = {"name": "Party", "color": "#ff00aa", "hold": False, "act": "preset", "param": "2", "room": 20, "drop": 1,
         "master": 180}


def t_save_roundtrip():
    with Restore():
        rev = pads()["rev"]
        with_pads({0: PARTY})
        d = pads()
        assert d["pads"][0] == PARTY, d["pads"][0]
        assert d["rev"] == rev + 1, (rev, d["rev"])


def t_stale_rev_409():
    with Restore():
        with_pads({0: PARTY})
        d = pads()
        lst = [empty_pad() for _ in range(16)]
        st, _ = save(lst, d["rev"] - 1)
        assert st == 409, st
        assert pads()["pads"][0] == PARTY


def t_save_normalizes():
    with Restore():
        rev = pads()["rev"]
        lst = [empty_pad() for _ in range(17)]
        lst[0].update({"name": "S", "act": "strobe", "hold": False})
        lst[1].update({"name": "R", "act": "none", "room": 250})
        lst[2].update({"name": "x" * 40, "act": "effect", "param": "rainbow"})
        lst[3].update({"name": "C", "act": "cue", "hold": True})
        lst[4].update({"name": "F", "color": "rot", "act": "blackout"})
        lst[16].update({"name": "Zuviel", "act": "blackout"})
        st, txt = save(lst, rev)
        assert st == 200, (st, txt)
        d = pads()["pads"]
        assert len(d) == 16
        assert d[0]["hold"] is True
        assert d[1]["room"] == 100
        assert len(d[2]["name"]) == 16
        assert d[3]["hold"] is False
        assert d[4]["color"] == "#4fc3f7"


def t_survives_restart():
    with Restore():
        with_pads({0: PARTY})
        time.sleep(7)  # Autosave
        restart_device()
        time.sleep(3)
        wait_device()
        req("/api/scheduleOverride?on=1")
        d = pads()
        assert d["pads"][0] == PARTY, d["pads"][0]
        # rev beginnt nach dem Neustart zufällig: eine alte Seite trifft ihn nicht zufällig wieder
        assert d["rev"] >= 1000, d["rev"]


# ---------------- Task 2 ----------------

def press(n, a="press"):
    """n = 1…16"""
    return req(f"/api/pad?n={n}&a={a}")


def status():
    return jget("/api/status")


def t_press_preset_lights():
    with Restore():
        with_pads({0: {"name": "P3", "act": "preset", "param": "3"}})
        st, txt = press(1)
        assert st == 200, (st, txt)
        d = pads()
        assert d["lit"][0] is True, d["lit"]
        assert status()["preset"] == 2, status()["preset"]


def t_press_effect_radio():
    with Restore():
        with_pads({0: {"name": "Rb", "act": "effect", "param": "rainbow"},
                   1: {"name": "Ds", "act": "effect", "param": "disco2"}})
        assert press(1)[0] == 200
        assert pads()["lit"][:2] == [True, False]
        assert press(2)[0] == 200
        assert pads()["lit"][:2] == [False, True]
        assert press(2)[0] == 200          # erneut: bleibt an (Radio)
        assert pads()["lit"][:2] == [False, True]
        assert status()["effect"] == "disco2"


def t_press_color():
    with Restore():
        with_pads({0: {"name": "Gr", "act": "color", "param": "#00ff00"}})
        assert press(1)[0] == 200
        cfg = jget("/api/getConfig")
        assert cfg["effect"] == "static" and cfg["color"] == "#00ff00", (cfg["effect"], cfg["color"])
        assert pads()["lit"][0] is True


def t_press_blackout_toggles():
    with Restore():
        with_pads({0: {"name": "BO", "act": "blackout"}})
        assert press(1)[0] == 200
        assert status()["blackout"] is True and pads()["lit"][0] is True
        assert press(1)[0] == 200
        assert status()["blackout"] is False and pads()["lit"][0] is False


def t_press_stops_autoshow():
    with Restore():
        req("/api/settings?autoShow=0")   # start without auto show (it may be on on the device)
        with_pads({0: {"name": "P2", "act": "preset", "param": "2"},
                   1: {"name": "AS", "act": "autoshow"}})
        assert press(2)[0] == 200
        assert jget("/api/getConfig")["autoShow"] is True
        assert pads()["lit"][1] is True
        assert press(1)[0] == 200
        assert jget("/api/getConfig")["autoShow"] is False


def t_missing_preset_is_refused():
    with Restore():
        with_pads({0: {"name": "X", "act": "preset", "param": "gibtsnicht", "room": 40}})
        before = status()["preset"]
        st, txt = press(1)
        assert st == 404, (st, txt)
        assert status()["preset"] == before
        assert pads()["room"] == 40      # Raumlicht trotzdem geschaltet


def t_room_only_press():
    with Restore():
        with_pads({0: {"name": "Raum", "room": 30}})
        before = status()
        assert press(1)[0] == 200
        d = pads()
        assert d["room"] == 30 and d["lit"][0] is True, (d["room"], d["lit"][0])
        after = status()
        assert (after["effect"], after["preset"]) == (before["effect"], before["preset"])
        assert isinstance(d["mqtt"], bool) and isinstance(d["locked"], bool)


RESTORED = -2   # /api/pads "room": Raumlicht wiederhergestellt


def t_room_second_tap_restores():
    """Zweites Antippen derselben Raumlicht-Taste stellt das Raumlicht wieder her."""
    with Restore():
        with_pads({0: {"name": "Dimm", "room": 30}})
        assert press(1)[0] == 200
        d = pads()
        assert d["room"] == 30 and d["lit"][0] is True, (d["room"], d["lit"][0])
        assert press(1)[0] == 200
        d = pads()
        assert d["room"] == RESTORED and d["lit"][0] is False, (d["room"], d["lit"][0])


def t_room_switch_then_restore():
    """Von einer Raumlicht-Taste zur nächsten: die erste geht aus, die zweite stellt wieder her."""
    with Restore():
        with_pads({0: {"name": "A", "room": 30}, 1: {"name": "B", "room": 60}})
        press(1)
        press(2)
        d = pads()
        assert d["room"] == 60 and d["lit"][:2] == [False, True], (d["room"], d["lit"][:2])
        press(2)
        d = pads()
        assert d["room"] == RESTORED and d["lit"][:2] == [False, False], (d["room"], d["lit"][:2])


def t_room_effect_pad_toggle():
    """Effekt-Taste mit Raumlicht: zweites Antippen stellt nur das Raumlicht wieder her."""
    with Restore():
        with_pads({0: {"name": "Kino", "act": "effect", "param": "rainbow", "room": 10}})
        req("/api/setEffect?name=static")
        press(1)
        assert pads()["lit"][0] is True
        press(1)
        d = pads()
        assert d["room"] == RESTORED and d["lit"][0] is False, (d["room"], d["lit"][0])
        assert status()["effect"] == "rainbow"


def t_hold_room_restores():
    """Halte-Taste mit Raumlicht: beim Loslassen wird das Raumlicht wiederhergestellt."""
    with Restore():
        with_pads({0: {"name": "H", "hold": True, "act": "none", "room": 5}})
        assert press(1, "down")[0] == 200
        assert pads()["room"] == 5
        assert press(1, "up")[0] == 200
        assert pads()["room"] == RESTORED, pads()["room"]


def t_mood_pad_ends_blackout():
    """Nach der Blackout-Taste schaltet eine Effekt-, Farb- oder Preset-Taste das Licht wieder an."""
    with Restore():
        with_pads({0: {"name": "Dunkel", "act": "blackout"},
                   1: {"name": "Rb", "act": "effect", "param": "rainbow"},
                   2: {"name": "Rot", "act": "color", "param": "#ff0000"}})
        for other in (2, 3):
            press(1)
            assert status()["blackout"] is True
            press(other)
            st = status()
            assert st["blackout"] is False, f"Taste {other}: Blackout bleibt an"
            assert pads()["lit"][0] is False


def t_hold_mood_during_blackout():
    """Halte-Taste mit Effekt im Blackout: sichtbar solange gedrückt, danach wieder Blackout."""
    with Restore():
        with_pads({0: {"name": "Dunkel", "act": "blackout"},
                   1: {"name": "Rb", "hold": True, "act": "effect", "param": "rainbow"}})
        press(1)
        assert status()["blackout"] is True
        assert press(2, "down")[0] == 200
        assert status()["blackout"] is False
        assert press(2, "up")[0] == 200
        assert status()["blackout"] is True


def t_pad_sets_drop():
    """Einrast-Taste mit Drop-Wahl stellt die Drop-Erkennung um; „nicht ändern“ lässt sie."""
    before = pads()["dropEnabled"]
    try:
        with Restore():
            with_pads({0: {"name": "Schlager", "act": "effect", "param": "disco", "drop": 0},
                       1: {"name": "EDM", "act": "effect", "param": "pump", "drop": 1},
                       2: {"name": "Rb", "act": "effect", "param": "rainbow"}})
            press(1)
            assert pads()["dropEnabled"] is False
            press(3)
            assert pads()["dropEnabled"] is False, "nicht ändern hat umgestellt"
            press(2)
            assert pads()["dropEnabled"] is True
    finally:
        req(f"/api/setDrop?on={int(before)}")


def t_hold_pad_drop_returns():
    """Halte-Taste mit Drop-Wahl: gilt nur solange gedrückt."""
    before = pads()["dropEnabled"]
    try:
        req("/api/setDrop?on=1")
        with Restore():
            with_pads({0: {"name": "Ruhig", "hold": True, "act": "none", "drop": 0}})
            assert press(1, "down")[0] == 200
            assert pads()["dropEnabled"] is False
            assert press(1, "up")[0] == 200
            assert pads()["dropEnabled"] is True
    finally:
        req(f"/api/setDrop?on={int(before)}")


def t_hold_pad_press_is_400():
    with Restore():
        with_pads({0: {"name": "St", "act": "strobe"}})
        assert press(1)[0] == 400
        assert press(17)[0] == 400
        assert press(0)[0] == 400


# ---------------- Task 3 ----------------

def look():
    c = jget("/api/getConfig")
    s = status()
    return (c["effect"], c["color"], s["preset"], s["master"], s["blackout"])


def t_hold_effect_restores():
    with Restore():
        with_pads({0: {"name": "Rb", "hold": True, "act": "effect", "param": "rainbow"}})
        req("/api/setEffect?name=static")
        before = look()
        assert press(1, "down")[0] == 200
        d = pads()
        assert status()["effect"] == "rainbow" and d["held"] == 1 and d["lit"][0] is True
        assert press(1, "up")[0] == 200
        assert look() == before, (look(), before)
        assert pads()["held"] == 0


def t_hold_timeout_restores():
    with Restore():
        with_pads({0: {"name": "Rb", "hold": True, "act": "effect", "param": "rainbow"}})
        req("/api/setEffect?name=static")
        before = look()
        assert press(1, "down")[0] == 200
        time.sleep(1.2)
        assert pads()["held"] == 0
        assert look() == before, (look(), before)


def t_hold_keepalive_keeps():
    with Restore():
        with_pads({0: {"name": "Rb", "hold": True, "act": "effect", "param": "rainbow"}})
        req("/api/setEffect?name=static")
        assert press(1, "down")[0] == 200
        t0 = time.time()
        while time.time() - t0 < 1.5:
            time.sleep(0.25)
            assert press(1, "keep")[0] == 200
        assert pads()["held"] == 1 and status()["effect"] == "rainbow"
        press(1, "up")
        assert status()["effect"] == "static"


def t_second_hold_restores_original():
    with Restore():
        with_pads({0: {"name": "Rb", "hold": True, "act": "effect", "param": "rainbow"},
                   1: {"name": "Gr", "hold": True, "act": "color", "param": "#00ff00"}})
        req("/api/setEffect?name=disco2")
        before = look()
        assert press(1, "down")[0] == 200
        assert press(2, "down")[0] == 200
        d = pads()
        assert d["held"] == 2 and d["lit"][:2] == [False, True]
        assert jget("/api/getConfig")["color"] == "#00ff00"
        assert press(2, "up")[0] == 200
        assert look() == before, (look(), before)


def t_hold_blackout():
    with Restore():
        with_pads({0: {"name": "BO", "hold": True, "act": "blackout"}})
        assert press(1, "down")[0] == 200
        assert status()["blackout"] is True
        assert press(1, "up")[0] == 200
        assert status()["blackout"] is False


def t_hold_flash_status():
    with Restore():
        with_pads({0: {"name": "Blitz", "act": "flash"}})
        before = look()
        assert press(1, "down")[0] == 200
        assert pads()["held"] == 1
        assert press(1, "keep")[0] == 200
        assert press(1, "up")[0] == 200
        assert pads()["held"] == 0
        assert look() == before


def t_hold_does_not_stop_autoshow():
    with Restore():
        with_pads({0: {"name": "Rb", "hold": True, "act": "effect", "param": "rainbow"}})
        req("/api/settings?autoShow=1")
        press(1, "down")
        press(1, "up")
        assert jget("/api/getConfig")["autoShow"] is True


# ---------------- Final-Review-Korrekturen ----------------

def t_late_keep_after_up_is_ignored():
    with Restore():
        with_pads({0: {"name": "Rb", "hold": True, "act": "effect", "param": "rainbow"}})
        req("/api/setEffect?name=static")
        press(1, "down")
        press(1, "up")
        assert press(1, "keep")[0] == 200
        assert pads()["held"] == 0, pads()["held"]
        assert status()["effect"] == "static"


def t_cue_list_waits_while_held():
    cues = json.loads(req("/api/cues")[1])["cues"]
    try:
        with Restore():
            st, txt = req("/api/saveCues", [{"preset": "1", "dur": 1, "beats": False},
                                            {"preset": "2", "dur": 1, "beats": False}])
            assert st == 200, (st, txt)
            with_pads({0: {"name": "Rb", "hold": True, "act": "effect", "param": "rainbow"}})
            assert req("/api/cue?action=start")[0] == 200
            time.sleep(0.5)
            press(1, "down")
            t0 = time.time()
            while time.time() - t0 < 3:
                time.sleep(0.25)
                press(1, "keep")
                assert status()["effect"] == "rainbow", status()["effect"]
            press(1, "up")
    finally:
        req("/api/cue?action=stop")
        req("/api/saveCues", cues)


def t_press_during_hold_sticks():
    with Restore():
        with_pads({0: {"name": "Blitz", "act": "flash"},
                   1: {"name": "P3", "act": "preset", "param": "3"}})
        req("/api/setEffect?name=static")
        press(1, "down")
        assert press(2)[0] == 200
        press(1, "up")
        assert status()["preset"] == 2, status()["preset"]


def t_pad_wakes_from_standby():
    """Braucht Stille im Raum; Standby nach 1 min."""
    old = jget("/api/getConfig")["standbyMin"]
    try:
        with Restore():
            with_pads({0: {"name": "Rb", "act": "effect", "param": "rainbow"}})
            req("/api/settings?standbyMin=1")
            t0 = time.time()
            while not status()["standby"]:
                if time.time() - t0 > 90:
                    raise Skip("kein Standby (Musik im Raum?)")
                time.sleep(2)
            assert press(1)[0] == 200
            time.sleep(2)
            s = status()
            assert s["standby"] is False and s["effect"] == "rainbow", (s["standby"], s["effect"])
    finally:
        req(f"/api/settings?standbyMin={old}")


# ---------------- Kleinigkeiten ----------------

def artnet_frame():
    pkt = b"Art-Net\x00" + struct.pack("<H", 0x5000) + bytes([0, 14, 0, 0, 0, 0]) + struct.pack(">H", 512) + bytes(512)
    socket.socket(socket.AF_INET, socket.SOCK_DGRAM).sendto(pkt, (HOST, 6454))


def t_locked_message_without_room():
    try:
        with Restore():
            with_pads({0: {"name": "Rb", "act": "effect", "param": "rainbow"},
                       1: {"name": "RbR", "act": "effect", "param": "rainbow", "room": 30}})
            assert req("/api/settings?netInput=1")[0] == 200
            time.sleep(0.5)
            artnet_frame()
            time.sleep(0.3)
            assert pads()["locked"] is True
            st, txt = press(1)
            assert st == 409 and "nicht ausgeführt" in txt, (st, txt)
            artnet_frame()
            st, txt = press(2)
            assert st == 409 and "nur das Raumlicht" in txt, (st, txt)
    finally:
        req("/api/settings?netInput=0")


def t_hold_is_not_autosaved():
    with Restore():
        with_pads({0: {"name": "Rb", "hold": True, "act": "effect", "param": "rainbow"}})
        req("/api/setEffect?name=static")      # Änderung, die in 5 s gespeichert wird
        press(1, "down")
        t0 = time.time()
        while time.time() - t0 < 7:
            time.sleep(0.25)
            press(1, "keep")
        restart_device()
        time.sleep(3)
        wait_device()
        req("/api/scheduleOverride?on=1")
        assert jget("/api/getConfig")["effect"] == "static", jget("/api/getConfig")["effect"]


def t_hold_restore_after_preset_delete():
    def names():
        return [p["name"] for p in json.loads(req("/api/presets")[1])]
    try:
        with Restore():
            for n in ("zz1", "zz2"):
                assert req("/api/savePreset?name=" + n)[0] == 200
            ids = names()
            assert req(f"/api/loadPreset?id={ids.index('zz2')}")[0] == 200
            with_pads({0: {"name": "Rb", "hold": True, "act": "effect", "param": "rainbow"}})
            press(1, "down")
            assert req(f"/api/deletePreset?id={ids.index('zz1')}&name=zz1")[0] == 200
            press(1, "up")
            assert status()["preset"] == names().index("zz2"), (status()["preset"], names())
    finally:
        for n in ("zz2", "zz1"):
            lst = names()
            if n in lst:
                req(f"/api/deletePreset?id={lst.index(n)}&name={n}")


def dmx_sum():
    r = urllib.request.Request(BASE + "/api/dmx")
    r.add_header("X-DMX", "1")
    with urllib.request.urlopen(r, timeout=5) as resp:
        return sum(resp.read())


def t_flash_release_is_hard():
    with Restore():
        with_pads({0: {"name": "Blitz", "act": "flash"}})
        req("/api/setColor?hex=%23ff0000")
        time.sleep(1.5)
        normal = dmx_sum()
        press(1, "down")
        time.sleep(0.5)
        press(1, "up")
        time.sleep(0.06)       # nächstes Effekt-Bild abwarten (alle ~25 ms); Ausblenden dauert 300 ms
        early = dmx_sum()
        assert early <= normal * 1.1 + 10, (early, normal)


# ---------------- Task 4 ----------------

def _mqtt_str(x):
    b = x.encode()
    return struct.pack("!H", len(b)) + b


def _mqtt_packet(ptype, body):
    n, rem = len(body), b""
    while True:
        d = n % 128
        n //= 128
        rem += bytes([d | (0x80 if n else 0)])
        if not n:
            return bytes([ptype]) + rem + body


def _mqtt_read(sock):
    hdr = sock.recv(1)
    if not hdr:
        raise AssertionError("MQTT-Verbindung geschlossen")
    mult, n = 1, 0
    while True:
        d = sock.recv(1)[0]
        n += (d & 127) * mult
        mult *= 128
        if not d & 128:
            break
    body = b""
    while len(body) < n:
        body += sock.recv(n - len(body))
    return hdr[0], body


def mqtt_subscribe(topic, broker=None):
    """Kleiner MQTT-3.1.1-Client ohne Login. Gibt den Socket zurück oder wirft Skip."""
    broker = broker or jget("/api/getConfig")["mqttCfg"]["host"]
    sock = socket.create_connection((broker, 1883), timeout=4)
    body = _mqtt_str("MQTT") + bytes([4, 2]) + struct.pack("!H", 30) + _mqtt_str("padtest%d" % os.getpid())
    sock.sendall(_mqtt_packet(0x10, body))
    t, b = _mqtt_read(sock)
    if t != 0x20 or b[1] != 0:
        sock.close()
        raise Skip("Broker lehnt Verbindung ohne Login ab – bitte in Home Assistant prüfen")
    sock.sendall(_mqtt_packet(0x82, struct.pack("!H", 1) + _mqtt_str(topic) + b"\x00"))
    t, _ = _mqtt_read(sock)
    assert t == 0x90, hex(t)
    return sock


def t_mqtt_room():
    sock = mqtt_subscribe("dmxcontroller/room")
    try:
        with Restore():
            with_pads({0: {"name": "Raum", "room": 30}})
            time.sleep(0.3)
            assert press(1)[0] == 200
            t0 = time.time()
            while time.time() - t0 < 3:
                t, body = _mqtt_read(sock)
                if t & 0xF0 == 0x30:
                    tl = struct.unpack("!H", body[:2])[0]
                    assert body[2:2 + tl] == b"dmxcontroller/room"
                    assert json.loads(body[2 + tl:]) == {"brightness": 30}, body
                    assert t & 1 == 0, "retained"
                    return
            raise AssertionError("keine Raumlicht-Nachricht")
    finally:
        sock.close()


# ---------------- Master pro Taste ----------------

def t_press_sets_master():
    with Restore():
        with_pads({0: {"name": "M", "master": 200}})
        req("/api/setMaster?value=50")
        assert press(1)[0] == 200
        assert status()["master"] == 200, status()["master"]


def t_preset_pad_master_wins():
    """Ein Preset bringt seinen eigenen Master mit; der Wert der Taste gilt danach."""
    with Restore():
        with_pads({0: {"name": "P2", "act": "preset", "param": "2", "master": 17}})
        assert press(1)[0] == 200
        assert status()["master"] == 17, status()["master"]


def t_hold_master_restored():
    with Restore():
        with_pads({0: {"name": "MH", "hold": True, "act": "strobe", "master": 255}})
        req("/api/setMaster?value=40")
        assert press(1, "down")[0] == 200
        assert status()["master"] == 255, status()["master"]
        press(1, "up")
        assert status()["master"] == 40, status()["master"]


def t_master_saved():
    with Restore():
        with_pads({0: {"name": "M", "master": 99}})
        assert pads()["pads"][0]["master"] == 99
        with_pads({0: {"name": "M", "master": 999}})
        assert pads()["pads"][0]["master"] == 255   # begrenzt


# ---------------- Aktive Taste auf der Live-Seite ----------------

def t_status_lists_active_pad():
    with Restore():
        with_pads({0: {"name": "Rb", "act": "effect", "param": "rainbow"}})
        req("/api/setEffect?name=static")
        assert status().get("pads", []) == [], status().get("pads")
        assert press(1)[0] == 200
        assert status()["pads"] == ["Rb"], status().get("pads")


def t_release_unlights_mood_pad():
    with Restore():
        with_pads({0: {"name": "Rb", "act": "effect", "param": "rainbow", "room": 30}})
        assert press(1)[0] == 200
        assert pads()["lit"][0] is True
        assert req("/api/padRelease")[0] == 200
        d = pads()
        assert d["lit"][0] is False, d["lit"][0]
        assert d["room"] == -2, d["room"]                 # room light restored
        assert status()["effect"] == "rainbow"            # the mood stays
        assert status().get("pads", []) == []
        assert press(1)[0] == 200                         # pressed again: active again
        assert pads()["lit"][0] is True


def t_release_ends_blackout_pad():
    with Restore():
        with_pads({0: {"name": "BO", "act": "blackout"}})
        req("/api/blackout?on=0")
        assert press(1)[0] == 200
        assert status()["blackout"] is True
        assert req("/api/padRelease")[0] == 200
        assert status()["blackout"] is False
        assert pads()["lit"][0] is False


def t_status_pad_sig_changes():
    with Restore():
        with_pads({0: {"name": "Rb", "act": "effect", "param": "rainbow", "room": 30}})
        req("/api/padRelease")
        sig = status()["padSig"]
        assert status()["padSig"] == sig            # stable while nothing changes
        assert press(1)[0] == 200
        sig2 = status()["padSig"]
        assert sig2 != sig, "Tastendruck ändert padSig nicht"
        assert req("/api/padRelease")[0] == 200
        assert status()["padSig"] != sig2, "Ausrasten ändert padSig nicht"
        rev = pads()["rev"]
        sig3 = status()["padSig"]
        with_pads({0: {"name": "Rb2", "act": "effect", "param": "rainbow"}})
        assert pads()["rev"] != rev
        assert status()["padSig"] != sig3, "Neue Belegung ändert padSig nicht"

def t_settings_password_get_rejected():
    """Passwörter in der URL → 400, und nichts aus dieser Anfrage wird übernommen."""
    cfg = jget("/api/getConfig")
    off = cfg["displayOffMin"]
    other = 7 if off != 7 else 8
    for name in ("mqttPass", "authPass", "otaPass", "apPass"):
        st, _ = req(f"/api/settings?{name}=geheim123&displayOffMin={other}")
        assert st == 400, f"GET mit {name} → {st}, erwartet 400"
    assert jget("/api/getConfig")["displayOffMin"] == off, "abgelehnte Anfrage hat trotzdem gespeichert"
    # Andere Einstellungen gehen weiter per GET und auch per POST-Formular
    r = urllib.request.Request(BASE + "/api/settings", data=f"displayOffMin={other}".encode(), method="POST")
    r.add_header("X-DMX", "1")
    r.add_header("Content-Type", "application/x-www-form-urlencoded")
    try:
        with urllib.request.urlopen(r, timeout=8) as resp:
            assert resp.status == 200
        assert jget("/api/getConfig")["displayOffMin"] == other, "POST-Formular nicht übernommen"
    finally:
        assert req(f"/api/settings?displayOffMin={off}")[0] == 200


# ---------------- Speichern als ein Schritt (#7) ----------------

def admin_req(path):
    import base64
    r = urllib.request.Request(BASE + path)
    r.add_header("X-DMX", "1")
    r.add_header("Authorization", "Basic " + base64.b64encode(f"admin:{ADMIN_PASS}".encode()).decode())
    try:
        with urllib.request.urlopen(r, timeout=8) as resp:
            return resp.status, resp.read().decode()
    except urllib.error.HTTPError as e:
        return e.code, e.read().decode()


def unique_pad():
    """Eine Taste, die sicher noch nicht so gespeichert ist (sonst ändert sich nur ein Eintrag)."""
    p = dict(PARTY)
    p["name"] = "J" + str(int(time.time()) % 100000)
    return p


def broken_save_then_restart(mode):
    """Ein Speichervorgang mit Grundeinstellung (Master) und Tasten bricht nach dem ersten
    Eintrag ab. Nach dem Neustart muss der Controller einen ganzen Stand haben, keinen gemischten."""
    with Restore():
        try:
            time.sleep(7)   # ein noch ausstehendes Autosave (z. B. vom vorigen Test) erst durchlaufen lassen
            old = status()["master"]
            new = 77 if old != 77 else 78
            st, txt = admin_req(f"/api/testSaveFault?mode={mode}&key=config")
            if st == 401:
                raise Skip("Admin-Login abgelehnt – DMX_ADMIN_PASS setzen")
            assert st == 200, (st, txt)
            assert req(f"/api/setMaster?value={new}")[0] == 200
            pad = unique_pad()
            with_pads({0: pad})
            time.sleep(9)   # Autosave (5 s Ruhe) läuft in den Fehler
            if mode == "fail":
                assert status()["saveError"] is True, "Schreibfehler wird nicht gemeldet"
                restart_device()
            time.sleep(3)
            wait_device()
            req("/api/scheduleOverride?on=1")
            st = status()
            got_pad = pads()["pads"][0]
            assert (st["master"] == new) == (got_pad == pad), \
                f"gemischter Stand: master {st['master']} (neu {new}), Taste 1 neu: {got_pad == pad}"
            assert st["master"] == new and got_pad == pad, "vollständiger neuer Stand nicht wiederhergestellt"
            assert st["saveError"] is False
        finally:
            admin_req("/api/testSaveFault?mode=off")


def t_save_error_then_restart_consistent():
    broken_save_then_restart("fail")


def t_power_cut_during_save_consistent():
    broken_save_then_restart("reboot")


def t_newer_save_beats_old_journal():
    """Nach einem gescheiterten Speichern klappt es wieder; eine spätere Einzeländerung
    (nur Master) muss nach dem Neustart gelten – nicht der Stand aus dem alten Journal."""
    with Restore():
        try:
            time.sleep(7)
            old = status()["master"]
            a, b = (77, 66) if old not in (77, 66) else (55, 44)
            st, _ = admin_req("/api/testSaveFault?mode=fail&key=config")
            if st == 401:
                raise Skip("Admin-Login abgelehnt – DMX_ADMIN_PASS setzen")
            req(f"/api/setMaster?value={a}")
            pad = unique_pad()
            with_pads({0: pad})
            time.sleep(9)
            assert status()["saveError"] is True
            assert admin_req("/api/testSaveFault?mode=off")[0] == 200
            t0 = time.time()
            while status()["saveError"] and time.time() - t0 < 30:   # Wiederholung nach 10 s
                time.sleep(1)
            assert status()["saveError"] is False, "Wiederholung speichert nicht"
            req(f"/api/setMaster?value={b}")
            time.sleep(8)
            restart_device()
            time.sleep(3)
            wait_device()
            req("/api/scheduleOverride?on=1")
            assert status()["master"] == b, f"master {status()['master']}, erwartet {b} (altes Journal gewann?)"
            assert pads()["pads"][0] == pad
        finally:
            admin_req("/api/testSaveFault?mode=off")


# ---------------- Feste Lampen-IDs (#14) ----------------

def dmx_bytes():
    r = urllib.request.Request(BASE + "/api/dmx")
    r.add_header("X-DMX", "1")
    with urllib.request.urlopen(r, timeout=5) as resp:
        return resp.read()


def save_lamps(fixtures, types):
    cfg = jget("/api/getConfig")
    st, txt = req("/api/saveConfig", {"fixtures": fixtures, "fixtureTypes": types, "rev": cfg["fixRev"]})
    assert st == 200, (st, txt)
    time.sleep(1.5)   # Speichern + DMX-Neustart im Effekt-Task


class RestoreLamps:
    """Merkt sich Lampenliste und Positionen und stellt beides am Ende wieder her."""

    def __enter__(self):
        cfg = jget("/api/getConfig")
        self.fixtures = cfg["fixtures"]
        self.types = cfg["fixtureTypes"]
        self.positions = [p["name"] for p in jget("/api/positions")]
        return self

    def __exit__(self, *exc):
        for p in jget("/api/positions"):
            if p["name"] not in self.positions:
                req(f"/api/deletePosition?id={p['id']}&name={urllib.request.quote(p['name'])}")
                break
        save_lamps(self.fixtures, self.types)
        return False


MH_TYPE = "MH14"   # Vorlage im Controller: Pan = Kanal 1, Tilt = Kanal 2


def t_rename_keeps_moving_head_settings():
    """Umbenennen + Verschieben in der Liste: Grenzen und gespeicherte Position bleiben an der Lampe."""
    with RestoreLamps() as orig:
        assert MH_TYPE in orig.types, "Typ MH14 fehlt"
        fx = [dict(f) for f in orig.fixtures] + [{"id": 0, "name": "T-MH", "start": 300, "type": MH_TYPE, "group": 0}]
        save_lamps(fx, orig.types)
        cfg = jget("/api/getConfig")
        idx = [f["name"] for f in cfg["fixtures"]].index("T-MH")
        new_id = cfg["fixtures"][idx]["id"]
        assert new_id > 0 and len({f["id"] for f in cfg["fixtures"]}) == len(cfg["fixtures"]), cfg["fixtures"]
        # Grenzen A/B setzen
        assert req(f"/api/move?id={idx}&p=10&t=20")[0] == 200
        assert req(f"/api/save?id={idx}&pt=A")[0] == 200
        assert req(f"/api/move?id={idx}&p=200&t=210")[0] == 200
        assert req(f"/api/save?id={idx}&pt=B")[0] == 200
        assert req("/api/savePosition?name=T-Pos")[0] == 200
        time.sleep(0.2)
        saved_pan = dmx_bytes()[299]
        # Umbenennen und an den Anfang schieben (gleiche id)
        lamps = jget("/api/getConfig")["fixtures"]
        me = [f for f in lamps if f["id"] == new_id][0]
        me = dict(me, name="T-Spot")
        save_lamps([me] + [f for f in lamps if f["id"] != new_id], orig.types)
        cfg = jget("/api/getConfig")
        assert cfg["fixtures"][0]["name"] == "T-Spot" and cfg["fixtures"][0]["id"] == new_id
        sel = jget("/api/select?id=0")
        assert (sel["pMin"], sel["pMax"], sel["tMin"], sel["tMax"]) == (10, 200, 20, 210), sel
        # Position fährt die umbenannte Lampe an
        assert req("/api/move?id=0&p=50&t=60")[0] == 200
        pos = [p for p in jget("/api/positions") if p["name"] == "T-Pos"][0]
        assert pos["heads"] == 1 and not pos.get("ambiguous"), pos
        assert req(f"/api/loadPosition?id={pos['id']}&name=T-Pos")[0] == 200
        time.sleep(0.2)
        assert dmx_bytes()[299] == saved_pan, (dmx_bytes()[299], saved_pan)


def t_old_positions_with_duplicate_names_are_ambiguous():
    """Ein Backup von vor den IDs: Positionsköpfe mit eindeutigem Namen werden zugeordnet,
    doppelte Namen gelten als mehrdeutig (nicht geraten), gelöschte Lampen fallen weg."""
    st, txt = admin_req("/api/backup")
    if st == 401:
        raise Skip("Admin-Login abgelehnt – DMX_ADMIN_PASS setzen")
    assert st == 200
    original = txt
    old = json.loads(txt)
    old.pop("fxNext", None)
    for f in old["fixtures"]:
        f.pop("id", None)
    base = {"pMin": 0, "pMax": 255, "tMin": 0, "tMax": 255, "auto": False, "group": 0, "extra": [0, 0, 0, 0]}
    old["fixtures"] += [dict(base, name="MH", start=300, type=MH_TYPE), dict(base, name="MH", start=320, type=MH_TYPE),
                        dict(base, name="Solo", start=340, type=MH_TYPE)]
    old["positions"] = [{"name": "Alt", "heads": [{"f": "MH", "p": 1, "t": 2}, {"f": "MH", "p": 3, "t": 4},
                                                 {"f": "Solo", "p": 77, "t": 88}, {"f": "Weg", "p": 7, "t": 8}]}]

    def restore(text):
        r = urllib.request.Request(BASE + "/api/restore", data=text.encode(), method="POST")
        r.add_header("X-DMX", "1")
        r.add_header("Content-Type", "application/json")   # sonst als Formular gelesen → 501
        import base64
        r.add_header("Authorization", "Basic " + base64.b64encode(f"admin:{ADMIN_PASS}".encode()).decode())
        with urllib.request.urlopen(r, timeout=15) as resp:
            assert resp.status == 200
        time.sleep(6)
        wait_device()
        req("/api/scheduleOverride?on=1")

    try:
        restore(json.dumps(old))
        cfg = jget("/api/getConfig")
        ids = [f["id"] for f in cfg["fixtures"]]
        assert all(ids) and len(set(ids)) == len(ids), ids
        pos = [p for p in jget("/api/positions") if p["name"] == "Alt"]
        assert pos, jget("/api/positions")
        pos = pos[0]
        assert pos["heads"] == 3, pos            # "Weg" gibt es nicht mehr
        assert pos["ambiguous"] == ["MH"], pos
        solo = [f["name"] for f in cfg["fixtures"]].index("Solo")
        mh = [i for i, f in enumerate(cfg["fixtures"]) if f["name"] == "MH"]
        for i in mh + [solo]:
            req(f"/api/move?id={i}&p=128&t=128")
        assert req(f"/api/loadPosition?id={pos['id']}&name=Alt")[0] == 200
        time.sleep(0.2)
        d = dmx_bytes()
        assert d[339] == 77 and d[340] == 88, (d[339], d[340])        # Solo angefahren
        assert d[299] == 128 and d[319] == 128, (d[299], d[319])      # mehrdeutige nicht geraten
    finally:
        restore(original)


TESTS = {name[2:]: fn for name, fn in globals().items() if name.startswith("t_")}


def main():
    names = sys.argv[1:] or list(TESTS)
    failed = 0
    protect_pads()
    for n in names:
        try:
            TESTS[n]()
            print(f"PASS {n}")
        except Skip as e:
            print(f"SKIP {n}: {e}")
        except Exception as e:
            failed += 1
            print(f"FAIL {n}: {type(e).__name__}: {e}")
    unprotect_pads()
    print(f"{len(names) - failed}/{len(names)} ok")
    sys.exit(1 if failed else 0)


if __name__ == "__main__":
    main()
