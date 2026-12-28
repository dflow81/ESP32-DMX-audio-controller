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
#include "audio_load.h"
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

    // API: pin assignment (page System → "Anschlüsse"). Applied at boot → saving restarts.
    server.on("/api/pins", HTTP_GET, [](AsyncWebServerRequest *req){
        JsonDocument doc;
        bool psram = psramFound();
        PinConfig cur;
        {
            StateLock lock;
            cur = state.pins;
        }
        pinsToJson(cur, doc["pins"].to<JsonObject>());
        pinsToJson(pinDefaults(), doc["defaults"].to<JsonObject>());
        JsonArray out = doc["out"].to<JsonArray>();
        JsonArray in = doc["in"].to<JsonArray>();
        for (int p = 0; p < 40; p++) {
            if (pinAllowed(p, ROLE_OUT, psram)) out.add(p);
            if (pinAllowed(p, ROLE_IN, psram)) in.add(p);
        }
        doc["psram"] = psram;
        int8_t esc[PIN_BUTTONS];
        int n = escapePins(cur, esc);
        JsonArray e = doc["escape"].to<JsonArray>();
        for (int i = 0; i < n; i++) e.add(esc[i]);
        String json;
        serializeJson(doc, json);
        req->send(200, "application/json", json);
    });

    // ?check=1 only validates (no login, nothing saved); otherwise login like the Wi-Fi
    // (not needed via the hotspot: way out of a bad layout), save and restart
    server.on("/api/pins", HTTP_POST, [](AsyncWebServerRequest *req){
            if (!req->hasParam("check") && !wifiChangeAllowed(req)) req->requestAuthentication();
        }, NULL,
    [](AsyncWebServerRequest *req, uint8_t *data, size_t len, size_t index, size_t total){
        bool checkOnly = req->hasParam("check");
        if (!checkOnly && !wifiChangeAllowed(req)) return;
        const char *body = collectBody(req, data, len, index, total);
        if (!body) return;

        JsonDocument doc;
        PinConfig cfg;
        if (deserializeJson(doc, body, total) || !pinsFromJson(doc.as<JsonObjectConst>(), cfg)) {
            req->send(400, "text/plain", "Ungültige Pin-Angaben");
            return;
        }
        const char *err = validatePins(cfg, psramFound());
        if (err) { req->send(400, "text/plain", err); return; }
        if (checkOnly) {
            JsonDocument res;
            res["ok"] = true;
            int8_t esc[PIN_BUTTONS];
            int n = escapePins(cfg, esc);
            JsonArray e = res["escape"].to<JsonArray>();
            for (int i = 0; i < n; i++) e.add(esc[i]);
            String json;
            serializeJson(res, json);
            req->send(200, "application/json", json);
            return;
        }
        bool saved;
        {
            StateLock lock;
            state.pins = cfg;
            saved = saveConfig();
        }
        if (!saved) { req->send(500, "text/plain", "Speichern fehlgeschlagen"); return; }
        req->send(200, "text/plain", "OK");
        scheduleRestart(1500);
    });

    // Pins back to the factory layout → restart (own name: "/api/pins" also matches "/api/pins/…")
    server.on("/api/resetPins", HTTP_POST, [](AsyncWebServerRequest *req){
        if (!wifiChangeAllowed(req)) { req->requestAuthentication(); return; }
        bool saved;
        {
            StateLock lock;
            state.pins = pinDefaults();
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
        // Audio: share of compute time in one analysis step (FFT_HOP = 512 samples, 11.6 ms;
        // the 1024-sample window overlaps by half). us/maxUs in µs as before.
        JsonObject a = doc["audio"].to<JsonObject>();
        uint32_t stepUs = audioStepUs(audioSampleRate());
        a["core"] = CORE_AUDIO;
        a["us"] = loadStats.audioUs;
        a["maxUs"] = loadStats.audioMaxUs;
        a["stepUs"] = stepUs;
        a["percent"] = audioLoadPercent(loadStats.audioUs, stepUs);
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
        doc["heapInternal"] = heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
        WebFileStats fst = webFileStats();
        JsonObject web = doc["web"].to<JsonObject>();
        web["sends"] = fst.sends;
        web["queued"] = fst.queued;
        web["busyHeap"] = fst.busyHeap;
        web["busyQueue"] = fst.busyQueue;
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
        uint8_t buf[512];
        int n;
        {
            StateLock lock;
            n = getDMXOutput(buf, sizeof(buf));
        }
        // The stream copies the bytes: the server sends later, a shared buffer could
        // meanwhile hold the frame of a second request
        AsyncResponseStream *res = req->beginResponseStream("application/octet-stream", n);
        res->write(buf, n);
        res->addHeader("Cache-Control", "no-store");
        req->send(res);
    });

    // API (device tests only, admin login): simulate a broken save.
    // mode=fail&key=config → writing that entry fails until off/restart;
    // mode=reboot&key=config → the ESP restarts right before writing it (like a power cut); mode=off
    server.on("/api/testSaveFault", HTTP_GET, [](AsyncWebServerRequest *req){
        if (!adminAuthorized(req)) return;
        String m = req->hasParam("mode") ? req->getParam("mode")->value() : "";
        String key = req->hasParam("key") ? req->getParam("key")->value() : "";
        int mode = m == "fail" ? 1 : m == "reboot" ? 2 : m == "off" ? 0 : -1;
        if (mode < 0 || !setSaveFault(mode, key)) {
            req->send(400, "text/plain", "mode=fail|reboot|off, key=config|presets|cues|chases|wifi|pads");
            return;
        }
        req->send(200, "text/plain", "OK");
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
