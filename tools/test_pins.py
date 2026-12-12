#!/usr/bin/env python3
"""Gerätetests für die Pin-Einstellung (laufen gegen den echten Controller).

Aufruf:  python3 tools/test_pins.py [testname ...]     (ohne Namen: alle)
Umgebung: DMX_HOST (Standard 192.168.178.163), DMX_ADMIN (Standard admin:dmxupdate)

Tests mit „restart“ im Namen starten den Controller neu (Licht kurz aus) und setzen die
Pins danach auf Werkseinstellung zurück.
"""
import copy
import json
import os
import sys
import time
import urllib.error
import urllib.request

HOST = os.environ.get("DMX_HOST", "192.168.178.163")
BASE = "http://" + HOST
ADMIN = os.environ.get("DMX_ADMIN", "admin:dmxupdate").split(":", 1)

DEFAULTS = {"micWs": 5, "micSck": 18, "micSd": 19, "dmxTx": 32, "dmxEn": 33,
            "display": True, "sda": 22, "scl": 21,
            "buttons": [{"pin": 25, "fn": "strobe"}, {"pin": 26, "fn": "blackout"},
                        {"pin": 27, "fn": "fog"}, {"pin": 14, "fn": "tap"},
                        {"pin": 13, "fn": "next"}]}


class Skip(Exception):
    pass


def req(path, body=None, method=None, login=False, raw=None):
    """Gibt (status, text) zurück, ohne bei 4xx eine Ausnahme zu werfen."""
    data = raw if raw is not None else (None if body is None else json.dumps(body).encode())
    r = urllib.request.Request(BASE + path, data=data, method=method or ("POST" if data is not None else "GET"))
    r.add_header("X-DMX", "1")
    if data:
        r.add_header("Content-Type", "application/json")
    handlers = []
    if login:
        pm = urllib.request.HTTPPasswordMgrWithDefaultRealm()
        pm.add_password(None, BASE, ADMIN[0], ADMIN[1])
        handlers.append(urllib.request.HTTPDigestAuthHandler(pm))
    opener = urllib.request.build_opener(*handlers)
    try:
        with opener.open(r, timeout=8) as resp:
            return resp.status, resp.read().decode()
    except urllib.error.HTTPError as e:
        return e.code, e.read().decode()


def jget(path):
    st, txt = req(path)
    assert st == 200, f"{path} → {st} {txt}"
    return json.loads(txt)


def pins():
    return jget("/api/pins")


def check(p):
    return req("/api/pins?check=1", p)


def with_changes(**kw):
    p = copy.deepcopy(DEFAULTS)
    p.update(kw)
    return p


def wait_device(timeout=90):
    time.sleep(3)   # restart is scheduled 1.5 s after the answer
    t0 = time.time()
    ok = 0      # Wi-Fi sometimes drops once more right after connecting → 3 answers in a row
    while time.time() - t0 < timeout:
        try:
            ok = ok + 1 if req("/api/version")[0] == 200 else 0
        except Exception:
            ok = 0
        if ok >= 3:
            req("/api/scheduleOverride?on=1")
            return
        time.sleep(1)
    raise AssertionError("Controller kommt nicht zurück")


def reset_pins():
    if pins()["pins"] != DEFAULTS:
        st, txt = req("/api/resetPins", login=True, raw=b"")
        assert st == 200, f"resetPins → {st} {txt}"
        wait_device()
    assert pins()["pins"] == DEFAULTS


# ---------------- Task 1 ----------------

def t_get_shape():
    d = pins()
    for k in ("pins", "defaults", "out", "in", "psram", "escape"):
        assert k in d, k
    for p in (0, 2, 12, 15, 34):
        assert p not in d["out"], p
    for p in range(34, 40):
        assert p in d["in"] and p not in d["out"], p
    assert 18 in d["out"] and 18 in d["in"]
    assert d["defaults"] == DEFAULTS, d["defaults"]
    assert d["pins"] == DEFAULTS, d["pins"]
    assert d["escape"] == [14], d["escape"]


def t_defaults_after_update():
    # Device had no "pins" before the update → factory layout, also in the backup
    st, txt = req("/api/backup", login=True)
    assert st == 200, st
    assert json.loads(txt)["pins"] == DEFAULTS


def t_check_ok():
    st, txt = check(DEFAULTS)
    assert st == 200, (st, txt)
    assert json.loads(txt)["escape"] == [14]


def t_check_conflict_400():
    st, txt = check(with_changes(micSd=32))
    assert st == 400 and "doppelt" in txt, (st, txt)


def t_check_forbidden_400():
    st, txt = check(with_changes(dmxTx=12))
    assert st == 400 and "nicht erlaubt" in txt, (st, txt)
    p = with_changes()
    p["buttons"].append({"pin": 2, "fn": "tap"})
    st, txt = check(p)
    assert st == 400, (st, txt)
    st, txt = check(with_changes(dmxTx=34))
    assert st == 400 and "Eingang" in txt, (st, txt)


def t_check_display_off_ok():
    p = with_changes(display=False)
    p["buttons"].append({"pin": 22, "fn": "prev"})
    st, txt = check(p)
    assert st == 200, (st, txt)
    p["display"] = True
    st, txt = check(p)
    assert st == 400, (st, txt)


def t_check_escape_moves():
    p = with_changes()
    p["buttons"][3] = {"pin": 4, "fn": "tap"}
    st, txt = check(p)
    assert st == 200 and json.loads(txt)["escape"] == [4], (st, txt)
    p["buttons"][3] = {"pin": 4, "fn": "strobe"}
    p["buttons"].append({"pin": 14, "fn": "flash"})
    st, txt = check(p)
    assert st == 200 and json.loads(txt)["escape"] == [], (st, txt)


def t_bad_json_400():
    p = with_changes()
    p["buttons"] = [{"pin": x, "fn": "tap"} for x in (4, 5, 13, 14, 16, 17, 23, 25, 26)]
    assert check(p)[0] == 400
    p = with_changes()
    p["buttons"].append({"pin": 4, "fn": "pad", "pad": 17})
    assert check(p)[0] == 400
    p = with_changes()
    p["buttons"].append({"pin": 4, "fn": "xyz"})
    assert check(p)[0] == 400
    assert check(with_changes(micWs="5"))[0] == 400
    assert req("/api/pins?check=1", raw=b"{kaputt")[0] == 400


def t_save_needs_login():
    st, _ = req("/api/pins", with_changes(dmxEn=-1))
    assert st == 401, st
    st, _ = req("/api/resetPins", raw=b"")
    assert st == 401, st
    assert pins()["pins"] == DEFAULTS


def t_save_roundtrip_restart():
    new = with_changes()
    new["buttons"][4] = {"pin": 13, "fn": "prev"}
    new["buttons"].append({"pin": 4, "fn": "pad", "pad": 1})
    try:
        st, txt = req("/api/pins", new, login=True)
        assert st == 200, (st, txt)
        wait_device()
        assert pins()["pins"] == new, pins()["pins"]
    finally:
        reset_pins()


# ---------------- Task 2 ----------------

def t_restore_keeps_pins_restart():
    # Own backup, but with a different wiring in it → after the restore the device keeps its pins
    st, txt = req("/api/backup", login=True)
    assert st == 200, st
    backup = json.loads(txt)
    backup["pins"]["dmxTx"] = 23
    backup["pins"]["buttons"][0]["fn"] = "prev"
    try:
        st, txt = req("/api/restore", backup, login=True)
        assert st == 200, (st, txt)
        wait_device()
        assert pins()["pins"] == DEFAULTS, pins()["pins"]
    finally:
        reset_pins()


# ---------------- Task 3 ----------------

def t_buttons_from_config_restart():
    # Button on free GPIO 4 (internal pull-up → not pressed): must not trigger anything at boot
    new = with_changes()
    new["buttons"].append({"pin": 4, "fn": "blackout"})
    before = jget("/api/status")
    try:
        st, txt = req("/api/pins", new, login=True)
        assert st == 200, (st, txt)
        wait_device()
        time.sleep(2)
        now = jget("/api/status")
        assert now["blackout"] == before["blackout"], now["blackout"]
        assert now["master"] == before["master"]
    finally:
        reset_pins()


# ---------------- Task 4 ----------------

def t_page_has_pins_section():
    st, html = req("/wifi")
    assert st == 200, st
    assert 'id="pinsSection"' in html
    assert "include/buttons.h" not in html


def t_no_escape_warning_names_usb():
    # Without an escape pin, a forgotten password can only be fixed by flashing via USB
    st, html = req("/wifi")
    assert st == 200, st
    assert "Kein Notausgang belegt – lege einen Tap-Taster an. Ohne Notausgang hilft bei vergessenem Passwort nur" in html
    for f in ("docs/manual/Handbuch.md", "docs/manual/Manual.en.md"):
        txt = open(os.path.join(os.path.dirname(__file__), "..", f), encoding="utf-8").read()
        assert "dort **Pins auf Werkseinstellung** – dann ist GPIO 14" not in txt, f
        assert "USB" in txt.split("otausgang")[-1] or "USB" in txt.split("mergency reset (forgotten")[-1], f


TESTS = {k: v for k, v in globals().items() if k.startswith("t_")}


def main():
    names = sys.argv[1:] or list(TESTS)
    failed = 0
    for n in names:
        try:
            TESTS[n]()
            print(f"PASS {n}")
        except Skip as e:
            print(f"SKIP {n}: {e}")
        except Exception as e:
            failed += 1
            print(f"FAIL {n}: {type(e).__name__}: {e}")
    print(f"{len(names) - failed}/{len(names)} ok")
    sys.exit(1 if failed else 0)


if __name__ == "__main__":
    main()
