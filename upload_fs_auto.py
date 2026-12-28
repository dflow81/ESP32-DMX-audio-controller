Import("env")
import json, os, re, time, urllib.error, urllib.request

def built_version():
    path = os.path.join(env.subst("$BUILD_DIR"), "generated", "fw_version.h")
    try:
        m = re.search(r'FW_VERSION "(.*)"', open(path).read())
        return m.group(1) if m else None
    except OSError:
        return None

# After an upload via Wi-Fi: is the new firmware really running? If a freshly written firmware
# fails to start, the bootloader silently goes back to the previous one – the upload itself
# still reported success.
def verify_running(env, ui_too=True):
    want = built_version()
    if not want or env.subst("$UPLOAD_PROTOCOL") != "espota":
        return
    host = env.subst("$UPLOAD_PORT")
    have, boot = None, {}
    deadline = time.time() + 90
    while time.time() < deadline:
        try:
            req = urllib.request.Request("http://%s/api/version" % host, headers={"X-DMX": "1"})
            with urllib.request.urlopen(req, timeout=5) as r:
                v = json.load(r)
            have, boot = v.get("fw"), v.get("boot", {})
            if have == want and (not ui_too or v.get("ui") == want):
                print("=== Controller läuft mit %s ===" % want)
                return
            if have == want:
                have = "%s, Oberfläche %s" % (have, v.get("ui"))
        except urllib.error.HTTPError as e:
            if e.code == 401:   # password protection on: the check needs the login
                print("Hinweis: Passwortschutz ist an – laufende Version nicht prüfbar.")
                return
        except Exception:
            pass
        time.sleep(3)
    print("\n" + "!" * 70)
    print("ACHTUNG: Auf dem Controller läuft %s statt %s." % (have or "(keine Antwort)", want))
    if boot.get("rollback"):
        print("  Die neue Firmware ist nicht gestartet (Rücksprung aus %s)." % boot["rollback"])
    print("  Upload wiederholen; passiert es wieder, per USB anschließen und den seriellen Monitor ansehen.")
    print("!" * 70 + "\n")

def after_upload(source, target, env):
    print("=== Uploading LittleFS filesystem ===")
    # Upload the file system only for the environment in use (USB or OTA).
    # Run PlatformIO through its own Python, so "pio" doesn't have to be in PATH.
    rc = env.Execute('"$PYTHONEXE" -m platformio run -e %s -t uploadfs' % env["PIOENV"])
    verify_running(env, ui_too=(rc == 0))
    if rc:
        print("\n" + "!" * 70)
        print("ACHTUNG: Das Hochladen der Weboberfläche ist fehlgeschlagen – Firmware und")
        print("  Oberfläche passen jetzt nicht zusammen. Wiederholen mit:")
        print("  pio run -e %s -t uploadfs" % env["PIOENV"])
        print("!" * 70 + "\n")
        env.Exit(1)

env.AddPostAction("upload", after_upload)
