#include <Arduino.h>
#include <ArduinoOTA.h>
#include <Update.h>
#include <LittleFS.h>
#include <esp_partition.h>
#include <new>
#include "ota.h"
#include "state.h"
#include "web.h"
#include "web_util.h"
#include "github_update.h"

// ------------------------------------------------------------
// Shared logic for both update paths
// ------------------------------------------------------------

// Settings live in NVS, so a file system update leaves them untouched.
void otaBeginUpdate(bool fs) {
    StateLock lock;           // waits if the effect task is currently saving
    state.otaActive = true;   // no more auto-save from now on
    if (fs) {
        stopConfigJournal();  // a running save finishes its journal first
        LittleFS.end();       // unmount the file system before it is overwritten
    }
    Serial.printf("OTA: Update gestartet (%s)\n", fs ? "Dateisystem" : "Firmware");
}

// ------------------------------------------------------------
// Update page (stored in the firmware, works even without a file system)
// ------------------------------------------------------------
static const char UPDATE_PAGE[] PROGMEM = R"rawliteral(<!DOCTYPE html>
<html lang="de">
<head>
<meta charset="UTF-8">
<meta name="viewport" content="width=device-width, initial-scale=1.0">
<title>Update - ESP32 DMX Controller</title>
<link rel="stylesheet" href="/style.css">
<script src="/app.js"></script>
<script src="/i18n.js"></script>
<style>
  /* works without the file system too (then without style.css/app.js) */
  body { background:#0f1115; color:#e8eaed; font-family:system-ui, Arial, sans-serif; margin:0; }
  .ota { max-width:560px; margin:0 auto; padding:14px 12px; }
  .ota .card { background:#181b21; border:1px solid #2c313b; border-radius:10px; padding:16px; margin-bottom:12px; }
  .ota input[type=file] { width:100%; margin:12px 0; color:#ccc; }
  .ota button { width:100%; padding:12px; }
  .ota .bar { height:10px; background:#333; border-radius:5px; overflow:hidden; margin-top:12px; }
  .ota .fill { height:100%; width:0; background:#4fc3f7; transition:width .2s; }
  .ota .hint { font-size:12px; color:#8b93a1; }
  #msg { margin-top:10px; min-height:1.2em; }
  .ota .ver b { color:#e8eaed; }
  .ota .gh-row { display:flex; gap:8px; margin-top:12px; }
  .ota .gh-row button { flex:1; }
  .ota .notes { white-space:pre-wrap; max-height:220px; overflow-y:auto; font-size:12px; color:#b8bec9;
               background:#11141a; border:1px solid #2c313b; border-radius:6px; padding:8px; margin:10px 0 0; }
  .ota .warn { color:#ffb74d; }
  .ota .err { color:#ef5350; }
</style>
</head>
<body>
<nav class="nav" data-page="system">
  <a href="/">Live</a> <a href="/dmxconfig">Lampen</a> <a href="/wifi">System</a> <a href="/update">Update</a>
</nav>
<div class="ota">
  <div class="page-head"><h1>Update &amp; Backup</h1></div>
  <div class="card">
    <b>Update von GitHub</b>
    <div class="hint ver">Installiert: Firmware <b id="verFw">–</b> · Oberfläche <b id="verUi">–</b></div>
    <div class="hint warn" id="verMismatch" style="display:none;">Firmware und Oberfläche haben unterschiedliche Versionen.</div>
    <div id="ghInfo" style="margin-top:10px;"></div>
    <div class="notes" id="ghNotes" style="display:none;"></div>
    <div class="bar" id="ghBar" style="display:none;"><div class="fill" id="ghFill"></div></div>
    <div class="gh-row">
      <button id="ghCheckBtn" onclick="ghCheck()">Nach Updates suchen</button>
      <button id="ghInstallBtn" onclick="ghInstall()" style="display:none;">Installieren</button>
    </div>
    <div class="hint" style="margin-top:8px;">Der Controller lädt Firmware und Oberfläche selbst von GitHub (Internet nötig).
      Während des Updates stehen Licht und Musik etwa eine Minute still.</div>
  </div>
  <div class="card">
    <b>Firmware-Datei hochladen</b>
    <div class="hint">Datei: .pio/build/esp32dev/firmware.bin</div>
    <input type="file" id="fw" accept=".bin">
    <button onclick="upload('fw','firmware')">Firmware hochladen</button>
  </div>
  <div class="card">
    <b>Dateisystem (Web-Oberfläche)</b>
    <div class="hint">Datei: .pio/build/esp32dev/littlefs.bin (erstellen mit "Build Filesystem Image").
      Deine Einstellungen (Fixtures, WLAN) bleiben erhalten.</div>
    <input type="file" id="fs" accept=".bin">
    <button onclick="upload('fs','fs')">Dateisystem hochladen</button>
  </div>
  <div class="card">
    <label><input type="checkbox" id="autoBackup" checked onchange="localStorage.setItem('autoBackup', this.checked ? 1 : 0)">
      Vor jedem Update automatisch ein Backup herunterladen</label>
  </div>
  <div class="card">
    <b>Einstellungen sichern</b>
    <div class="hint">Fixtures, Typen, Presets und alle Einstellungen als Datei.
      Das WLAN-Passwort ist nicht enthalten und bleibt beim Wiederherstellen erhalten.</div>
    <button style="margin-top:12px;" onclick="downloadBackup().catch(e => document.getElementById('msg').textContent = e.message)">Backup herunterladen</button>
    <input type="file" id="backupFile" accept=".json,application/json">
    <button onclick="restoreBackup()">Backup wiederherstellen</button>
  </div>
  <div class="card">
    <div class="bar"><div class="fill" id="fill"></div></div>
    <div id="msg"></div>
  </div>
</div>
<script>
if (localStorage.getItem("autoBackup") === "0") document.getElementById("autoBackup").checked = false;

// ---------- Update from GitHub ----------
const $ = id => document.getElementById(id);
// With the API header even without /app.js (this page must also work with a broken file system)
const apiFetch = (url, opt) => fetch(url, Object.assign({}, opt, { headers: Object.assign({ "X-DMX": "1" }, (opt || {}).headers) }));
const sleep = ms => new Promise(r => setTimeout(r, ms));
let ghRepo = "", ghFw = "", ghTimer = null;
let ghExpect = null, ghLost = 0, ghSeenMode = false, ghStart = 0;   // while installing

function ghSetInfo(text, cls) {
  const el = $("ghInfo");
  el.textContent = text;
  el.className = cls || "";
}

// "v1.2.3-4-gabc" → [1,2,3], null if it is no version number
function ghParse(v) {
  const m = /^v?(\d+)(?:\.(\d+))?(?:\.(\d+))?/i.exec(v || "");
  return m ? [+m[1], +(m[2] || 0), +(m[3] || 0)] : null;
}
// Newer than the installed firmware? (a development build "v1.0-3-g…" counts as v1.0)
function ghNewer(latest, current) {
  const a = ghParse(latest), b = ghParse(current);
  if (!a) return false;
  if (!b) return true;
  for (let i = 0; i < 3; i++) if (a[i] !== b[i]) return a[i] > b[i];
  return false;
}

function ghShowVersions(v) {
  ghRepo = v.repo;
  ghFw = v.fw;
  $("verFw").textContent = v.fw;
  $("verUi").textContent = v.ui;
  $("verMismatch").style.display = v.ui !== v.fw && v.ui !== "unbekannt" ? "" : "none";
}

function ghReset() {
  $("ghInstallBtn").style.display = "none";
  $("ghNotes").style.display = "none";
  $("ghBar").style.display = "none";
}

// r = { latest, name, notes, newer, installable }
function ghShowRelease(r) {
  ghReset();
  if (r.newer) ghSetInfo("Neue Version verfügbar: " + r.latest, "warn");
  else ghSetInfo("Aktuell – neuestes Release ist " + r.latest + ".");
  if (!r.installable) return;
  const inst = $("ghInstallBtn");
  inst.style.display = "";
  inst.textContent = r.newer ? r.latest + " installieren" : r.latest + " erneut installieren";
  inst.dataset.version = r.latest;
  if (r.notes) {
    $("ghNotes").textContent = (r.name && r.name !== r.latest ? r.name + "\n\n" : "") + r.notes;
    $("ghNotes").style.display = "";
  }
}

// Look for the newest release: the browser asks GitHub itself (costs the controller nothing)
async function ghCheck() {
  $("ghCheckBtn").disabled = true;
  ghReset();
  ghSetInfo("Suche auf GitHub …");
  try {
    let r;
    try {
      r = await fetch("https://api.github.com/repos/" + ghRepo + "/releases/latest", { signal: AbortSignal.timeout(10000) });
    } catch (e) {
      // This browser has no internet (e.g. connected to the controller's hotspot):
      // the controller can still fetch and install the newest release itself
      ghSetInfo("Dein Browser erreicht GitHub nicht. Der Controller kann das neueste Release trotzdem selbst laden, wenn er Internet hat.", "warn");
      const inst = $("ghInstallBtn");
      inst.style.display = "";
      inst.textContent = "Neuestes Release installieren";
      inst.dataset.version = "";
      return;
    }
    if (r.status === 404) throw new Error("Auf GitHub gibt es noch kein Release");
    if (!r.ok) throw new Error("GitHub antwortet mit Fehler " + r.status);
    const j = await r.json();
    ghShowRelease({ latest: j.tag_name, name: j.name, notes: j.body || "", newer: ghNewer(j.tag_name, ghFw),
                    installable: (j.assets || []).some(a => a.name.endsWith("-firmware.bin")) });
  } catch (e) {
    ghSetInfo("Fehler: " + e.message, "err");
  } finally {
    $("ghCheckBtn").disabled = false;
  }
}

async function ghInstall() {
  const ver = $("ghInstallBtn").dataset.version;
  if (!confirm((ver || "Neuestes Release") + " von GitHub installieren? Licht und Musik stoppen kurz, der Controller startet danach neu.")) return;
  $("ghInstallBtn").disabled = $("ghCheckBtn").disabled = true;
  if ($("autoBackup").checked) {
    ghSetInfo("Backup wird heruntergeladen …");
    try {
      await downloadBackup();
    } catch (e) {
      if (!confirm("Das Backup hat nicht geklappt. Trotzdem ohne Backup aktualisieren?")) {
        ghSetInfo("Abgebrochen.");
        $("ghInstallBtn").disabled = $("ghCheckBtn").disabled = false;
        return;
      }
    }
  }
  const r = await apiFetch("/api/update/install", { method: "POST" }).catch(() => null);
  $("ghInstallBtn").disabled = $("ghCheckBtn").disabled = false;
  if (!r || !r.ok) {
    ghSetInfo("Fehler: " + (r ? await r.text() : "Verbindung abgebrochen."), "err");
    return;
  }
  ghReset();
  ghSetInfo("Neustart in den Update-Modus …");
  ghFollow(ver, false);
}

// Follows the installation: restart → update mode (download) → restart → new version
function ghFollow(expect, seenMode) {
  ghExpect = expect;
  ghSeenMode = seenMode;
  ghLost = 0;
  ghStart = Date.now();
  $("ghCheckBtn").disabled = true;
  clearTimeout(ghTimer);
  ghTimer = setTimeout(ghPoll, 2000);
}

async function ghPoll() {
  let v;
  try {
    const r = await apiFetch("/api/version", { cache: "no-store", signal: AbortSignal.timeout(6000) });
    v = await r.json();
  } catch (e) {
    ghLost++;   // the controller restarts
    if (Date.now() - ghStart > 25 * 60000) {
      ghSetInfo("Der Controller meldet sich nicht mehr. Bitte die Seite neu laden.", "err");
      return;
    }
    ghSetInfo("Neustart … (" + ghLost + ")");
    ghTimer = setTimeout(ghPoll, 2000);
    return;
  }
  ghShowVersions(v);
  if (v.updateMode) {
    ghSeenMode = true;
    $("ghBar").style.display = "";
    const p = v.progress || 0;
    $("ghFill").style.width = p + "%";
    if (v.state === "done") ghSetInfo("Fertig. Neustart …");
    else if (v.state === "error") ghSetInfo("Fehler: " + v.error + " – neuer Versuch …", "err");
    else if (!v.phase) ghSetInfo("Update-Modus: verbinde mit GitHub …");
    else ghSetInfo((v.phase === "fs" ? "Oberfläche" : "Firmware") + " wird geladen … " + p + " %");
    ghTimer = setTimeout(ghPoll, 1000);
    return;
  }
  if (!ghSeenMode && !ghLost) {          // not restarted yet
    ghTimer = setTimeout(ghPoll, 1000);
    return;
  }
  // Back in normal operation
  $("ghCheckBtn").disabled = false;
  $("ghBar").style.display = "none";
  if (v.lastError) ghSetInfo("Update fehlgeschlagen: " + v.lastError, "err");
  else if (!ghExpect) ghSetInfo("Update beendet – der Controller läuft mit " + v.fw + ".");
  else if (v.fw === ghExpect) {
    ghSetInfo("Update auf " + ghExpect + " erfolgreich.");
    setTimeout(() => location.href = "/", 4000);
  } else ghSetInfo("Der Controller läuft wieder, aber mit " + v.fw + " statt " + ghExpect + ".", "err");
  ghExpect = null;
}

// On opening: show versions and look for a new release
apiFetch("/api/version", { cache: "no-store" }).then(r => r.json()).then(v => {
  ghShowVersions(v);
  if (v.updateMode) { ghFollow("", true); ghPoll(); return; }   // page opened during an installation
  if (v.lastError) { ghSetInfo("Das letzte Update ist fehlgeschlagen: " + v.lastError, "err"); return; }
  ghCheck();
}).catch(() => {});

// Fetches the backup and saves it as dmx-backup-YYYY-MM-DD.json
async function downloadBackup() {
  const r = await fetch("/api/backup");
  if (!r.ok) throw new Error("Backup fehlgeschlagen (" + r.status + ")");
  const url = URL.createObjectURL(await r.blob());
  const a = document.createElement("a");
  a.href = url;
  a.download = "dmx-backup-" + new Date().toISOString().slice(0, 10) + ".json";
  document.body.append(a);
  a.click();
  a.remove();
  setTimeout(() => URL.revokeObjectURL(url), 5000);
}

function restoreBackup() {
  const file = document.getElementById("backupFile").files[0];
  const msg = document.getElementById("msg");
  if (!file) { msg.textContent = "Bitte zuerst eine Backup-Datei wählen."; return; }
  if (!confirm("Alle aktuellen Einstellungen durch das Backup ersetzen?")) return;
  file.text().then(text => fetch("/api/restore", { method: "POST", headers: { "X-DMX": "1" }, body: text }))
    .then(async r => {
      if (r.ok) {
        msg.textContent = "Backup wiederhergestellt. Neustart … die Seite lädt gleich neu.";
        setTimeout(() => location.href = "/", 8000);
      } else {
        msg.textContent = "Fehler: " + await r.text();
      }
    })
    .catch(() => msg.textContent = "Verbindung abgebrochen.");
}

async function upload(inputId, type) {
  const file = document.getElementById(inputId).files[0];
  const msg = document.getElementById("msg");
  const fill = document.getElementById("fill");
  if (!file) { msg.textContent = "Bitte zuerst eine .bin-Datei wählen."; return; }
  document.querySelectorAll("button").forEach(b => b.disabled = true);
  if (document.getElementById("autoBackup").checked) {
    msg.textContent = "Backup wird heruntergeladen …";
    try {
      await downloadBackup();
    } catch (e) {
      if (!confirm("Das Backup hat nicht geklappt. Trotzdem ohne Backup aktualisieren?")) {
        msg.textContent = "Abgebrochen.";
        document.querySelectorAll("button").forEach(b => b.disabled = false);
        return;
      }
    }
  }
  const data = new FormData();
  data.append("update", file, file.name);
  const xhr = new XMLHttpRequest();
  xhr.open("POST", "/update?type=" + type);
  xhr.setRequestHeader("X-DMX", "1");
  xhr.upload.onprogress = e => {
    if (e.lengthComputable) {
      const p = Math.round(e.loaded / e.total * 100);
      fill.style.width = p + "%";
      msg.textContent = "Hochladen … " + p + " %";
    }
  };
  xhr.onload = () => {
    if (xhr.status === 200) {
      msg.textContent = "Update erfolgreich. Neustart … die Seite lädt gleich neu.";
      setTimeout(() => location.href = "/", 10000);
    } else {
      msg.textContent = "Fehler: " + xhr.responseText;
      document.querySelectorAll("button").forEach(b => b.disabled = false);
    }
  };
  xhr.onerror = () => {
    msg.textContent = "Verbindung abgebrochen.";
    document.querySelectorAll("button").forEach(b => b.disabled = false);
  };
  xhr.send(data);
}
</script>
</body>
</html>)rawliteral";

// ------------------------------------------------------------
// Web update (/update)
// ------------------------------------------------------------
// State of one upload request (in req->_tempObject, freed by the library with the request).
// Only one upload may write at a time: a second POST (or a foreign page) must not disturb it.
struct WebUpload {
    bool denied = false;    // no login / header
    bool started = false;   // Update.begin() was called for this request
    bool done = false;      // Update.end() succeeded
    size_t fsSize = 0;      // file system image: size of the partition (the image must match exactly)
    char error[160] = "";
};
static AsyncWebServerRequest *uploadOwner = nullptr;   // request that is writing right now

static WebUpload *uploadState(AsyncWebServerRequest *req) {
    if (!req->_tempObject) {
        void *mem = malloc(sizeof(WebUpload));
        if (mem) req->_tempObject = new (mem) WebUpload();
    }
    return (WebUpload *)req->_tempObject;
}

static void uploadFail(WebUpload *u, const String &msg) {
    strlcpy(u->error, msg.c_str(), sizeof(u->error));
}

static void setupWebUpdate() {
    // Partition sizes, read by check_partitions.py before every OTA upload from the PC:
    // a file system image built for a different partition table must not be written.
    // Harmless information → reachable without login.
    server.on("/partinfo", HTTP_GET, [](AsyncWebServerRequest *req) {
        const esp_partition_t *app = esp_partition_find_first(ESP_PARTITION_TYPE_APP, ESP_PARTITION_SUBTYPE_APP_OTA_0, nullptr);
        const esp_partition_t *fs = esp_partition_find_first(ESP_PARTITION_TYPE_DATA, ESP_PARTITION_SUBTYPE_DATA_SPIFFS, nullptr);
        char buf[96];
        snprintf(buf, sizeof(buf), "{\"app\":%u,\"fs\":%u,\"fsOffset\":%u}",
                 app ? (unsigned)app->size : 0, fs ? (unsigned)fs->size : 0, fs ? (unsigned)fs->address : 0);
        req->send(200, "application/json", buf);
    });

    server.on("/update", HTTP_GET, [](AsyncWebServerRequest *req) {
        if (!adminAuthorized(req)) return;
        req->send(200, "text/html", UPDATE_PAGE);
    });

    server.on("/update", HTTP_POST,
        // Called when the upload is complete
        [](AsyncWebServerRequest *req) {
            WebUpload *u = (WebUpload *)req->_tempObject;
            // Check the login here too: a request without a file (e.g. an auth probe)
            // never reaches the upload handler
            if ((u && u->denied) || !adminLoginOk(req)) return req->requestAuthentication();
            if (!u || (!u->started && !u->error[0])) {
                req->send(400, "text/plain", "Keine Datei empfangen");
                return;
            }
            bool ok = u->started && u->done && !u->error[0];
            AsyncWebServerResponse *res = req->beginResponse(ok ? 200 : 500, "text/plain", ok ? "OK" : u->error);
            res->addHeader("Connection", "close");
            req->send(res);
            if (u->started) {
                if (uploadOwner == req) uploadOwner = nullptr;
                // Restart only after the response was sent (in loop()). Also after a failed
                // update, because auto-save was blocked and the file system may be unmounted.
                scheduleRestart(1000);
            }
        },
        // Called for every chunk of the uploaded file
        [](AsyncWebServerRequest *req, const String &filename, size_t index,
           uint8_t *data, size_t len, bool final) {
            WebUpload *u = uploadState(req);
            if (!u) return;
            if (index == 0) {
                // The upload handler runs before the middleware → check login + header here
                if (!addressOk(req) || !adminLoginOk(req) || !apiHeaderOk(req)) {
                    u->denied = true;
                    return;
                }
                if (uploadOwner || state.otaActive) {
                    uploadFail(u, "Es läuft bereits ein Update");
                    return;
                }

                bool fs = req->hasParam("type") && req->getParam("type")->value() == "fs";
                if (fs) {
                    // A file system image always has exactly the size of its partition.
                    // If it doesn't fit (built for a different partition table), writing it
                    // would leave an unreadable file system → refuse before touching anything.
                    const esp_partition_t *p = esp_partition_find_first(ESP_PARTITION_TYPE_DATA,
                                                                        ESP_PARTITION_SUBTYPE_DATA_SPIFFS, nullptr);
                    size_t len = req->contentLength();   // file + a few hundred bytes of form data
                    if (p && (len < p->size || len > p->size + 4096)) {
                        uploadFail(u, String("Das Dateisystem-Image passt nicht zur Speicheraufteilung (") +
                                      String(p->size / 1024) + " KB erwartet). Firmware einmal per USB aufspielen.");
                        return;
                    }
                    if (p) u->fsSize = p->size;   // checked again on the real file size at the end
                }
                uploadOwner = req;
                u->started = true;
                // Connection lost in the middle: abort and restart cleanly (auto-save is
                // blocked, the file system may be unmounted)
                req->onDisconnect([req]() {
                    if (uploadOwner != req) return;
                    uploadOwner = nullptr;
                    if (Update.isRunning()) Update.abort();
                    Serial.println("OTA: Upload abgebrochen, Neustart");
                    scheduleRestart(1000);
                });
                otaBeginUpdate(fs);
                if (!Update.begin(UPDATE_SIZE_UNKNOWN, fs ? U_SPIFFS : U_FLASH)) {
                    uploadFail(u, String("Update.begin: ") + Update.errorString());
                }
            }
            if (u->denied || !u->started || u->error[0]) return;

            if (Update.write(data, len) != len) {
                uploadFail(u, String("Schreiben: ") + Update.errorString());
                Update.abort();
                return;
            }
            if (final) {
                // The request size above includes the form data: a few KB short would pass there
                if (u->fsSize && index + len != u->fsSize) {
                    uploadFail(u, String("Das Dateisystem-Image hat die falsche Größe (") + String((index + len) / 1024) +
                                  " statt " + String(u->fsSize / 1024) + " KB).");
                    Update.abort();
                    return;
                }
                if (Update.end(true)) {
                    u->done = true;
                    Serial.printf("OTA: Web-Update fertig (%u Bytes)\n", (unsigned)(index + len));
                } else {
                    uploadFail(u, String("Abschluss: ") + Update.errorString());
                }
            }
        });
}

// ------------------------------------------------------------
// ArduinoOTA (upload directly from PlatformIO via Wi-Fi)
// ------------------------------------------------------------
static void setupArduinoOTA() {
    ArduinoOTA.setHostname(OTA_HOSTNAME);
    ArduinoOTA.setPassword(otaPassword());

    ArduinoOTA.onStart([]() {
        otaBeginUpdate(ArduinoOTA.getCommand() == U_SPIFFS);
    });
    ArduinoOTA.onEnd([]() {
        Serial.println("OTA: fertig, Neustart");
    });
    ArduinoOTA.onError([](ota_error_t error) {
        Serial.printf("OTA: Fehler %u\n", error);
        scheduleRestart(1000); // restart cleanly (file system may have been unmounted)
    });
    ArduinoOTA.begin(); // also starts mDNS → http://dmx-controller.local
}

void setupOTA() {
    setupWebUpdate();
    setupGithubUpdate();
    setupArduinoOTA();
    Serial.printf("OTA bereit: http://%s.local/update\n", OTA_HOSTNAME);
}

static volatile bool otaPassDirty = false;
void otaPasswordChanged() { otaPassDirty = true; }

void handleOTA() {
    if (otaPassDirty) {   // new update password (from the web UI) → also for PlatformIO
        otaPassDirty = false;
        ArduinoOTA.setPassword(otaPassword());
    }
    // One update at a time: both write through the same global Update object. While a
    // web upload runs, PlatformIO's invitation stays unanswered (espota then reports that).
    if (uploadOwner) return;
    ArduinoOTA.handle();
}
