# Before an OTA upload (Wi-Fi): does the controller use the same partition table
# as this build (asked via http://<controller>/partinfo)?
#
# - Firmware: may go onto a controller with a different (older) table as long as it
#   fits into its app slot – it switches the table itself at the next start
#   (src/partition_migrate.cpp).
# - File system: only if the table matches, otherwise the image would have the wrong
#   size. Waits up to 3 minutes for the controller to come back after the switch.
#
# Skip the check (at your own risk): environment variable PIO_SKIP_PARTCHECK=1
Import("env")
import csv, json, os, time, urllib.request

OLD_APP_SIZE = 0x140000   # app slot of the old default table (firmware without /partinfo)

def expected():
    path = os.path.join(env["PROJECT_DIR"], env.GetProjectOption("board_build.partitions"))
    sizes = {}
    with open(path) as f:
        for row in csv.reader(l for l in f if l.strip() and not l.lstrip().startswith("#")):
            row = [c.strip() for c in row]
            if row[0] in ("app0", "spiffs"):
                sizes["app" if row[0] == "app0" else "fs"] = int(row[4], 0)
    return sizes

def ask(host):
    """Partition sizes of the controller, {} for old firmware without /partinfo, None if unreachable."""
    try:
        with urllib.request.urlopen("http://%s/partinfo" % host, timeout=5) as r:
            return json.load(r)
    except urllib.error.HTTPError:
        return {}            # answers, but doesn't know /partinfo → old firmware, old table
    except Exception:
        return None

def stop(lines):
    print("\n" + "=" * 70)
    for l in lines:
        print(l)
    print("=" * 70 + "\n")
    env.Exit(1)

def check_firmware(source, target, env):
    if os.environ.get("PIO_SKIP_PARTCHECK") == "1":
        return
    host, want = env.subst("$UPLOAD_PORT"), expected()
    have = ask(host)
    if have is None:
        return   # not reachable via HTTP: espota reports that itself
    if have.get("app") == want["app"] and have.get("fs") == want["fs"]:
        return
    slot = have.get("app", OLD_APP_SIZE)
    size = os.path.getsize(env.subst("$BUILD_DIR/${PROGNAME}.bin"))
    if size > slot:
        stop(["ABBRUCH: Die Firmware (%d KB) passt nicht in den App-Bereich des Controllers (%d KB)."
              % (size // 1024, slot // 1024),
              "  Einmal per USB aufspielen:  pio run -e esp32dev -t upload"])
    print("\n*** Der Controller hat noch die alte Speicheraufteilung. Die neue Firmware stellt sie")
    print("*** beim nächsten Start selbst um (1–2 Neustarts), danach folgt das Dateisystem.\n")

def check_fs(source, target, env):
    if os.environ.get("PIO_SKIP_PARTCHECK") == "1":
        return
    host, want = env.subst("$UPLOAD_PORT"), expected()
    deadline = time.time() + 180
    have = None
    while time.time() < deadline:
        have = ask(host)
        if have and have.get("app") == want["app"] and have.get("fs") == want["fs"]:
            return
        print("Warte auf den Controller mit der neuen Speicheraufteilung …")
        time.sleep(5)
    lines = ["ABBRUCH: Die Speicheraufteilung auf dem Controller passt nicht zum Dateisystem-Image."]
    if have:
        lines.append("  Controller: App %d KB, Dateisystem %d KB" % (have.get("app", 0) // 1024, have.get("fs", 0) // 1024))
    elif have == {}:
        lines.append("  Der Controller läuft noch mit einer älteren Firmware (ohne /partinfo).")
    else:
        lines.append("  Keine Antwort von http://%s/partinfo" % host)
    lines += ["  Erwartet:   App %d KB, Dateisystem %d KB" % (want["app"] // 1024, want["fs"] // 1024),
              "  Erst die Firmware aufspielen (pio run -e esp32dev_ota -t upload) – oder einmal per USB."]
    stop(lines)

if env.subst("$UPLOAD_PROTOCOL") == "espota":
    env.AddPreAction("upload", check_firmware)
    env.AddPreAction("uploadfs", check_fs)
