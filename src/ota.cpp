#include <Arduino.h>
#include <ArduinoOTA.h>
#include <Update.h>
#include <LittleFS.h>
#include <esp_partition.h>
#include "ota.h"
#include "state.h"
#include "web.h"
#include "web_util.h"

// ------------------------------------------------------------
// Shared logic for both update paths
// ------------------------------------------------------------

// Settings live in NVS, so a file system update leaves them untouched.
static void beginUpdate(bool fs) {
    StateLock lock;           // waits if the effect task is currently saving
    state.otaActive = true;   // no more auto-save from now on
    if (fs) LittleFS.end();   // unmount the file system before it is overwritten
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
</style>
</head>
<body>
<nav class="nav" data-page="update">
  <a href="/">Live</a> <a href="/dmxconfig">Lampen</a> <a href="/wifi">System</a> <a href="/update">Update</a>
</nav>
<div class="ota">
  <div class="page-head"><h1>Update &amp; Backup</h1></div>
  <div class="card">
    <b>Firmware</b>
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
static bool webUploadDenied = false;
static bool webUploadStarted = false;   // an update was actually begun for this request
static bool webUpdateDone = false;      // Update.end() succeeded
static String webUpdateError;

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
            // Check the login here too: a request without a file (e.g. an auth probe)
            // never reaches the upload handler
            if (webUploadDenied || !adminLoginOk(req)) {
                webUploadDenied = false;
                return req->requestAuthentication();
            }
            if (!webUploadStarted) {
                req->send(400, "text/plain", "Keine Datei empfangen");
                return;
            }
            bool ok = webUpdateDone && webUpdateError.isEmpty() && !Update.hasError();
            AsyncWebServerResponse *res = req->beginResponse(ok ? 200 : 500, "text/plain",
                                                             ok ? "OK" : webUpdateError.c_str());
            res->addHeader("Connection", "close");
            req->send(res);
            webUploadStarted = false;
            // Restart only after the response was sent (in loop()). Also after a failed
            // update, because auto-save was blocked and the file system may be unmounted.
            scheduleRestart(1000);
        },
        // Called for every chunk of the uploaded file
        [](AsyncWebServerRequest *req, const String &filename, size_t index,
           uint8_t *data, size_t len, bool final) {
            if (index == 0) {
                // The upload handler runs before the middleware → check login + header here
                webUploadDenied = !adminLoginOk(req) || !apiHeaderOk(req);
                webUpdateError = "";
                webUpdateDone = false;
                webUploadStarted = false;
                if (webUploadDenied) return;
                webUploadStarted = true;

                bool fs = req->hasParam("type") && req->getParam("type")->value() == "fs";
                if (fs) {
                    // A file system image always has exactly the size of its partition.
                    // If it doesn't fit (built for a different partition table), writing it
                    // would leave an unreadable file system → refuse before touching anything.
                    const esp_partition_t *p = esp_partition_find_first(ESP_PARTITION_TYPE_DATA,
                                                                        ESP_PARTITION_SUBTYPE_DATA_SPIFFS, nullptr);
                    size_t len = req->contentLength();   // file + a few hundred bytes of form data
                    if (p && (len < p->size || len > p->size + 4096)) {
                        webUpdateError = String("Das Dateisystem-Image passt nicht zur Speicheraufteilung (") +
                                         String(p->size / 1024) + " KB erwartet). Firmware einmal per USB aufspielen.";
                        return;
                    }
                }
                beginUpdate(fs);
                if (!Update.begin(UPDATE_SIZE_UNKNOWN, fs ? U_SPIFFS : U_FLASH)) {
                    webUpdateError = String("Update.begin: ") + Update.errorString();
                }
            }
            if (webUploadDenied || !webUpdateError.isEmpty()) return;

            if (Update.write(data, len) != len) {
                webUpdateError = String("Schreiben: ") + Update.errorString();
                Update.abort();
                return;
            }
            if (final) {
                if (Update.end(true)) {
                    webUpdateDone = true;
                    Serial.printf("OTA: Web-Update fertig (%u Bytes)\n", (unsigned)(index + len));
                } else {
                    webUpdateError = String("Abschluss: ") + Update.errorString();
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
        beginUpdate(ArduinoOTA.getCommand() == U_SPIFFS);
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
    ArduinoOTA.handle();
}
