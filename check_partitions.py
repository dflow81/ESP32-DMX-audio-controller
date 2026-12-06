# Before an OTA upload (Wi-Fi): does the controller use the same partition table
# as this build? If not, a file system image would be written with the wrong size
# and the web interface would be gone. A new partition table only gets onto the
# ESP32 via USB:   pio run -e esp32dev -t upload
# Skip the check (at your own risk): environment variable PIO_SKIP_PARTCHECK=1
Import("env")
import csv, json, os, urllib.request

def expected():
    path = os.path.join(env["PROJECT_DIR"], env.GetProjectOption("board_build.partitions"))
    sizes = {}
    with open(path) as f:
        for row in csv.reader(l for l in f if l.strip() and not l.lstrip().startswith("#")):
            row = [c.strip() for c in row]
            if row[0] in ("app0", "spiffs"):
                sizes["app" if row[0] == "app0" else "fs"] = int(row[4], 0)
    return sizes

def check(source, target, env):
    if os.environ.get("PIO_SKIP_PARTCHECK") == "1":
        return
    host = env.subst("$UPLOAD_PORT")
    want = expected()
    try:
        with urllib.request.urlopen("http://%s/partinfo" % host, timeout=10) as r:
            have = json.load(r)
    except Exception as e:
        have = None
        reason = str(e)
    if have is None or have.get("app") != want["app"] or have.get("fs") != want["fs"]:
        print("\n" + "=" * 70)
        print("ABBRUCH: Die Speicheraufteilung auf dem Controller passt nicht zu diesem Build.")
        if have is None:
            print("  (keine Antwort von http://%s/partinfo: %s)" % (host, reason))
            print("  Ältere Firmware kennt /partinfo nicht – sie hat noch die alte Aufteilung.")
        else:
            print("  Controller: App %d KB, Dateisystem %d KB" % (have.get("app", 0) // 1024, have.get("fs", 0) // 1024))
        print("  Erwartet:   App %d KB, Dateisystem %d KB" % (want["app"] // 1024, want["fs"] // 1024))
        print("  Einmal per USB aufspielen:  pio run -e esp32dev -t upload")
        print("=" * 70 + "\n")
        env.Exit(1)

if env.subst("$UPLOAD_PROTOCOL") == "espota":
    env.AddPreAction("upload", check)
    env.AddPreAction("uploadfs", check)
