// System: Wi-Fi, backup/restore, load, DMX monitor
#include <nvs.h>
#include "web.h"
#include "web_util.h"
#include "state.h"
#include <LittleFS.h>
#include <ArduinoJson.h>
#include <ESPAsyncWebServer.h>
#include <WiFi.h>
#include "ota.h"
#include "dmx.h"
#include "netinput.h"
#include "audio.h"
#include "schedule.h"
#include "mqtt.h"

// Request came in through the controller's own hotspot (not through the home network)?
static bool viaHotspot(AsyncWebServerRequest *req) {
    return (WiFi.getMode() & WIFI_MODE_AP) && req->client() &&
           req->client()->localIP() == WiFi.softAPIP();
}

static bool wifiChangeAllowed(AsyncWebServerRequest *req) {
    return addressOk(req) && (viaHotspot(req) || adminLoginOk(req));
}

void registerSystemRoutes() {
    // API: scan Wi-Fi networks
    // The scan runs in the background: 202 = still running (UI asks again), 200 = list
    server.on("/api/scanWifi", HTTP_GET, [](AsyncWebServerRequest *req){
        int n = WiFi.scanComplete();
        if (n == WIFI_SCAN_FAILED) {
            // Scanning isn't possible in pure AP mode → AP+STA
            if (WiFi.getMode() == WIFI_AP) WiFi.mode(WIFI_AP_STA);
            WiFi.scanNetworks(true);
            req->send(202, "text/plain", "Scan gestartet");
            return;
        }
        if (n == WIFI_SCAN_RUNNING) {
            req->send(202, "text/plain", "Scan läuft");
            return;
        }

        // Merge duplicate SSIDs (several access points), keep the strongest signal
        JsonDocument doc;
        JsonArray arr = doc.to<JsonArray>();
        for (int i = 0; i < n; i++) {
            String ssid = WiFi.SSID(i);
            if (ssid.isEmpty()) continue;
            bool dup = false;
            for (JsonObject o : arr) {
                if (o["ssid"] == ssid) {
                    if (WiFi.RSSI(i) > o["rssi"].as<int>()) o["rssi"] = WiFi.RSSI(i);
                    dup = true;
                    break;
                }
            }
            if (dup) continue;
            JsonObject o = arr.add<JsonObject>();
            o["ssid"] = ssid;
            o["rssi"] = WiFi.RSSI(i);
        }
        WiFi.scanDelete();

        String json;
        serializeJson(doc, json);
        req->send(200, "application/json", json);
    });

    // API: save Wi-Fi credentials → restart
    // Changing the Wi-Fi needs the admin login – except on the controller's own hotspot
    // (whoever is connected there already knows the hotspot password; needed for the first setup)
    server.on("/api/saveWifi", HTTP_POST, [](AsyncWebServerRequest *req){
            // Without login the body was ignored → request authentication
            if (!wifiChangeAllowed(req)) req->requestAuthentication();
        }, NULL,
    [](AsyncWebServerRequest *req, uint8_t *data, size_t len, size_t index, size_t total){
        if (!wifiChangeAllowed(req)) return;
        const char *body = collectBody(req, data, len, index, total);
        if (!body) return;

        JsonDocument doc;
        if (deserializeJson(doc, body, total) || !doc["ssid"].is<const char*>()) {
            req->send(400, "text/plain", "JSON Error");
            return;
        }
        String ssid = doc["ssid"].as<String>();
        String pass = doc["pass"] | "";
        if (ssid.isEmpty() || ssid.length() > 32) {
            req->send(400, "text/plain", "Ungültige SSID");
            return;
        }
        if (pass.length() > 63) {   // WPA2: max. 63 characters
            req->send(400, "text/plain", "WLAN-Passwort zu lang (max. 63 Zeichen)");
            return;
        }
        bool saved;
        {
            StateLock lock;
            state.wifi_ssid = ssid;
            state.wifi_pass = pass;
            saved = saveConfig();
        }
        // Not stored → no restart, otherwise the device would come up with the old network
        if (!saved) { req->send(500, "text/plain", "Speichern fehlgeschlagen"); return; }
        req->send(200, "text/plain", "OK");
        scheduleRestart(1500);
    });

    // API: delete Wi-Fi credentials → restart in access point mode
    server.on("/api/clearWifi", HTTP_POST, [](AsyncWebServerRequest *req){
        if (!wifiChangeAllowed(req)) { req->requestAuthentication(); return; }
        bool saved;
        {
            StateLock lock;
            state.wifi_ssid = "";
            state.wifi_pass = "";
            saved = saveConfig();
        }
        if (!saved) { req->send(500, "text/plain", "Speichern fehlgeschlagen"); return; }
        req->send(200, "text/plain", "OK");
        scheduleRestart(1500);
    });

    // API: task load (to check the distribution across the cores)
    server.on("/api/load", HTTP_GET, [](AsyncWebServerRequest *req){
        static uint32_t lastFrames = 0;
        static unsigned long lastMs = 0;
        unsigned long now = millis();
        uint32_t frames = loadStats.dmxFrames;
        float fps = (lastMs && now > lastMs) ? (frames - lastFrames) * 1000.0f / (now - lastMs) : 0;
        lastFrames = frames;
        lastMs = now;

        JsonDocument doc;
        // Audio: share of compute time in one microphone frame (1024 samples = 23.2 ms)
        JsonObject a = doc["audio"].to<JsonObject>();
        a["core"] = CORE_AUDIO;
        a["us"] = loadStats.audioUs;
        a["maxUs"] = loadStats.audioMaxUs;
        a["percent"] = loadStats.audioUs * 100 / 23220;
        JsonObject e = doc["effect"].to<JsonObject>();
        e["core"] = CORE_LIGHT;
        e["us"] = loadStats.effectUs;
        e["maxUs"] = loadStats.effectMaxUs;
        JsonObject d = doc["dmx"].to<JsonObject>();
        d["core"] = CORE_LIGHT;
        d["us"] = loadStats.dmxUs;
        d["maxUs"] = loadStats.dmxMaxUs;
        d["fps"] = roundf(fps * 10) / 10;
        JsonObject disp = doc["display"].to<JsonObject>();
        disp["core"] = CORE_AUDIO;
        disp["us"] = loadStats.displayUs;

        // Free stack per task (bytes) – shows whether the stack sizes are sufficient
        JsonObject st = doc["stackFree"].to<JsonObject>();
        if (loadStats.audioTask)   st["audio"]   = uxTaskGetStackHighWaterMark(loadStats.audioTask);
        if (loadStats.effectTask)  st["effect"]  = uxTaskGetStackHighWaterMark(loadStats.effectTask);
        if (loadStats.dmxTask)     st["dmx"]     = uxTaskGetStackHighWaterMark(loadStats.dmxTask);
        if (loadStats.displayTask) st["display"] = uxTaskGetStackHighWaterMark(loadStats.displayTask);

        doc["heapFree"] = ESP.getFreeHeap();
        doc["heapMin"]  = ESP.getMinFreeHeap();
        doc["heapBlock"] = ESP.getMaxAllocHeap();   // largest free block (TLS needs ~16 KB at once)
        nvs_stats_t nvs;                              // settings memory (20 KB, 32-byte entries)
        if (nvs_get_stats(NULL, &nvs) == ESP_OK) {
            JsonObject n = doc["nvs"].to<JsonObject>();
            n["used"] = nvs.used_entries;
            n["free"] = nvs.free_entries;
            n["total"] = nvs.total_entries;
        }
        String json;
        serializeJson(doc, json);
        req->send(200, "application/json", json);
    });

    // API: currently sent DMX values (binary, 1 byte per channel) for the DMX monitor
    server.on("/api/dmx", HTTP_GET, [](AsyncWebServerRequest *req){
        static uint8_t buf[512];
        int n;
        {
            StateLock lock;
            n = getDMXOutput(buf, sizeof(buf));
        }
        AsyncWebServerResponse *res = req->beginResponse(200, "application/octet-stream", buf, n);
        res->addHeader("Cache-Control", "no-store");
        req->send(res);
    });

    // API: download backup (without Wi-Fi password; login as for /update)
    server.on("/api/backup", HTTP_GET, [](AsyncWebServerRequest *req){
        if (!adminAuthorized(req)) return;
        String json;
        {
            StateLock lock;
            json = exportConfigJson();
        }
        AsyncWebServerResponse *res = req->beginResponse(200, "application/json", json);
        res->addHeader("Content-Disposition", "attachment; filename=\"dmx-backup.json\"");
        req->send(res);
    });

    // API: restore backup → restart
    server.on("/api/restore", HTTP_POST,
        [](AsyncWebServerRequest *req){
            // Without login the body was ignored → request authentication
            if (!adminLoginOk(req)) req->requestAuthentication();
        }, NULL,
        [](AsyncWebServerRequest *req, uint8_t *data, size_t len, size_t index, size_t total){
            if (!addressOk(req) || !adminLoginOk(req)) return;
            const char *body = collectBody(req, data, len, index, total, MAX_RESTORE_BODY);
            if (!body) return;

            String error;
            bool ok;
            {
                StateLock lock;
                ok = importConfigJson(body, total, error);
            }
            if (!ok) {
                req->send(400, "text/plain", error);
                return;
            }
            req->send(200, "text/plain", "OK");
            scheduleRestart(1500);
        });
}
