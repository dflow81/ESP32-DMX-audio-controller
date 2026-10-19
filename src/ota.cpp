#include <Arduino.h>
#include <ArduinoOTA.h>
#include <Update.h>
#include <LittleFS.h>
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
<script src="/i18n.js"></script>
<style>
  body { background:#111; color:#ddd; font-family:Arial, sans-serif; margin:0; }
  .ota { max-width:520px; margin:20px auto; padding:0 16px; }
  .ota .card { background:#1e1e1e; border-radius:10px; padding:16px; margin-bottom:16px; }
  .ota input[type=file] { width:100%; margin:12px 0; color:#ccc; }
  .ota button { width:100%; padding:12px; }
  .ota .bar { height:10px; background:#333; border-radius:5px; overflow:hidden; margin-top:12px; }
  .ota .fill { height:100%; width:0; background:#4fc3f7; transition:width .2s; }
  .ota .hint { font-size:12px; color:#999; }
  #msg { margin-top:10px; min-height:1.2em; }
</style>
</head>
<body>
<div class="nav">
  <img src="/logo.svg" class="nav-logo" alt="">
  <a href="/">Home</a>
  <a href="/wifi">WLAN</a>
  <a href="/dmxconfig">DMX</a>
  <a href="/mh">Moving Head</a>
  <a href="/lauflicht">Lauflicht</a>
  <a href="/monitor">Monitor</a>
  <a href="/update" class="active">Update</a>
</div>
<div class="ota">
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
    <b>Einstellungen sichern</b>
    <div class="hint">Fixtures, Typen, Presets und alle Einstellungen als Datei.
      Das WLAN-Passwort ist nicht enthalten und bleibt beim Wiederherstellen erhalten.</div>
    <a href="/api/backup" download="dmx-backup.json"><button style="margin-top:12px;">Backup herunterladen</button></a>
    <input type="file" id="backupFile" accept=".json,application/json">
    <button onclick="restoreBackup()">Backup wiederherstellen</button>
  </div>
  <div class="card">
    <div class="bar"><div class="fill" id="fill"></div></div>
    <div id="msg"></div>
  </div>
</div>
<script>
function restoreBackup() {
  const file = document.getElementById("backupFile").files[0];
  const msg = document.getElementById("msg");
  if (!file) { msg.textContent = "Bitte zuerst eine Backup-Datei wählen."; return; }
  if (!confirm("Alle aktuellen Einstellungen durch das Backup ersetzen?")) return;
  file.text().then(text => fetch("/api/restore", { method: "POST", body: text }))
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

function upload(inputId, type) {
  const file = document.getElementById(inputId).files[0];
  const msg = document.getElementById("msg");
  const fill = document.getElementById("fill");
  if (!file) { msg.textContent = "Bitte zuerst eine .bin-Datei wählen."; return; }
  document.querySelectorAll("button").forEach(b => b.disabled = true);
  const data = new FormData();
  data.append("update", file, file.name);
  const xhr = new XMLHttpRequest();
  xhr.open("POST", "/update?type=" + type);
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
    server.on("/update", HTTP_GET, [](AsyncWebServerRequest *req) {
        if (!adminAuthorized(req)) return;
        req->send(200, "text/html", UPDATE_PAGE);
    });

    server.on("/update", HTTP_POST,
        // Called when the upload is complete
        [](AsyncWebServerRequest *req) {
            // Check the login here too: a request without a file (e.g. an auth probe)
            // never reaches the upload handler
            if (webUploadDenied || (!authActive() && !req->authenticate(OTA_USER, OTA_PASSWORD))) {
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
                webUploadDenied = !authActive() && !req->authenticate(OTA_USER, OTA_PASSWORD);
                webUpdateError = "";
                webUpdateDone = false;
                webUploadStarted = false;
                if (webUploadDenied) return;
                webUploadStarted = true;

                bool fs = req->hasParam("type") && req->getParam("type")->value() == "fs";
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
    ArduinoOTA.setPassword(OTA_PASSWORD);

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

void handleOTA() {
    ArduinoOTA.handle();
}
