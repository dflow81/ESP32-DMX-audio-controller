#!/usr/bin/env python3
"""Gerätetests für die Audio-/Beat-Auswertung (laufen gegen den echten Controller).

Aufruf:  python3 tools/test_beat.py [testname ...]     (ohne Namen: alle)
Umgebung: DMX_HOST (Standard 192.168.178.163)

Die Erkennung selbst wird auf dem PC mit erzeugten Testsignalen geprüft
(tools/beat_test.cpp); hier nur Rechenzeit und Lebenszeichen am Gerät.
"""
import json
import os
import sys
import time
import urllib.error
import urllib.request

HOST = os.environ.get("DMX_HOST", "192.168.178.163")
BASE = "http://" + HOST


def jget(path):
    r = urllib.request.Request(BASE + path)
    r.add_header("X-DMX", "1")
    with urllib.request.urlopen(r, timeout=8) as resp:
        return json.loads(resp.read().decode())


def t_audio_load():
    # Step every 11.6 ms: mean well below, peak below 9 ms
    jget("/api/load")          # first call resets the max value window
    time.sleep(3)
    a = jget("/api/load")["audio"]
    assert a["us"] < 5000, a
    assert a["maxUs"] < 9000, a


def t_audio_alive():
    levels = set()
    for _ in range(5):
        levels.add(round(jget("/api/status")["level"], 5))
        time.sleep(0.3)
    assert len(levels) > 1, levels


def t_status_has_strength():
    # Pump brightness follows the beat strength (damped in breakdowns)
    st = jget("/api/status")
    assert "beatStrength" in st, sorted(st)
    assert 0.0 <= st["beatStrength"] <= 1.0, st["beatStrength"]


TESTS = {k: v for k, v in globals().items() if k.startswith("t_")}


def main():
    names = sys.argv[1:] or list(TESTS)
    failed = 0
    for n in names:
        try:
            TESTS[n]()
            print(f"PASS {n}")
        except Exception as e:
            failed += 1
            print(f"FAIL {n}: {type(e).__name__}: {e}")
    print(f"{len(names) - failed}/{len(names)} ok")
    sys.exit(1 if failed else 0)


if __name__ == "__main__":
    main()
