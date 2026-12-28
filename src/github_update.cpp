// Update from GitHub: find the newest release and install it (firmware + web UI).
// All network work runs in its own task, the web routes only start it and report its state.
#include <memory>
#include <new>
#include <Arduino.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include <Update.h>
#include <LittleFS.h>
#include <Preferences.h>
#include <ArduinoJson.h>
#include <esp_partition.h>
#include <esp_ota_ops.h>
#include <esp_system.h>
#include <functional>
#include "fw_version.h"
#include "github_roots.h"
#include "github_update.h"
#include "ota.h"
#include "state.h"
#include "web.h"
#include "web_util.h"

const char *firmwareVersion() { return FW_VERSION; }

#define GH_NVS "ghupdate"            // NVS: "pending" (install after restart), "error" (last failure)
#define GH_ATTEMPTS 3                // tries per step (weak Wi-Fi)
#define GH_MODE_TIMEOUT_MS (20UL * 60 * 1000)   // update mode: restart at the latest after 20 min

// Version of the web UI in the file system (data/version.txt), read once at boot
static String uiVersion;
static bool updateMode = false;
static String lastError;             // why the last installation failed (shown once after the restart)

enum GhState : uint8_t { GH_IDLE, GH_INSTALLING, GH_DONE, GH_ERROR };
static const char *const GH_STATE_NAMES[] = {"idle", "installing", "done", "error"};

// Shared between the task and the web routes → only touch while holding ghMutex
static SemaphoreHandle_t ghMutex;
static struct {
    GhState state = GH_IDLE;
    String latest, fwUrl, fsUrl, error;
    String phase;                    // "firmware" / "fs" while installing
    uint8_t progress = 0;            // 0–100 of the current phase
} gh;

struct GhLock {
    GhLock()  { xSemaphoreTake(ghMutex, portMAX_DELAY); }
    ~GhLock() { xSemaphoreGive(ghMutex); }
};

static void setError(const String &msg) {
    Serial.println("GitHub-Update: " + msg);
    GhLock l;
    gh.state = GH_ERROR;
    gh.error = msg;
}

// Details for "connection refused" & co.: TLS error + largest free memory block
static String netDetail(WiFiClientSecure &client, int code) {
    char tls[96] = "";
    int e = client.lastError(tls, sizeof(tls));
    String d = HTTPClient::errorToString(code);
    if (e) d += String(", TLS ") + e + ": " + tls;
    d += String(", RAM-Block ") + ESP.getMaxAllocHeap() / 1024 + " KB";
    return d;
}

// Opens url with GET. Redirects (downloads go from github.com to the asset server) are
// followed here, so every server is checked with its own small set of root certificates
// (all of them at once need too much RAM). Returns the HTTP code (200 = body ready),
// < 0 for connection errors with details in "detail".
// Host name of an https address ("" if it is not https)
static String urlHost(const String &url) {
    if (!url.startsWith("https://")) return String();
    int end = url.indexOf('/', 8);
    String host = url.substring(8, end < 0 ? url.length() : end);
    int colon = host.indexOf(':');
    if (colon >= 0) host.remove(colon);
    host.toLowerCase();
    return host;
}

static int openUrl(WiFiClientSecure &client, HTTPClient &http, String url, const char *accept, String &detail) {
    static const char *HEADERS[] = {"Location"};
    for (int hop = 0; hop < 4; hop++) {
        String host = urlHost(url);
        if (host.isEmpty()) {
            detail = "keine https-Adresse";
            return HTTPC_ERROR_CONNECTION_REFUSED;
        }
        bool download = host.endsWith(".githubusercontent.com");
        client.setCACert(download ? GITHUB_CA_DOWNLOAD : GITHUB_CA_GITHUB);
        client.setHandshakeTimeout(30);
        http.setTimeout(20000);
        http.setConnectTimeout(15000);
        http.useHTTP10(true);   // no chunked transfer → the body can be read as a plain stream
        http.setFollowRedirects(HTTPC_DISABLE_FOLLOW_REDIRECTS);
        http.setUserAgent("ESP32-DMX-Controller/" FW_VERSION);
        if (!http.begin(client, url)) {
            detail = "ungültige Adresse";
            return HTTPC_ERROR_CONNECTION_REFUSED;
        }
        if (accept) http.addHeader("Accept", accept);
        http.collectHeaders(HEADERS, 1);
        int code = http.GET();
        if (code == 301 || code == 302 || code == 303 || code == 307 || code == 308) {
            String next = http.header("Location");
            // Relative redirect ("/path") → same server
            if (next.startsWith("//")) next = "https:" + next;
            else if (next.startsWith("/")) next = "https://" + host + next;
            url = next;
            http.end();
            client.stop();
            continue;
        }
        if (code < 0) detail = netDetail(client, code);
        return code;
    }
    detail = "zu viele Weiterleitungen";
    return HTTPC_ERROR_CONNECTION_REFUSED;
}

// ------------------------------------------------------------
// Newest release from the GitHub API: download addresses
// ------------------------------------------------------------
static bool checkLatest() {
    WiFiClientSecure client;
    HTTPClient http;
    String detail;
    int code = openUrl(client, http, "https://api.github.com/repos/" GITHUB_REPO "/releases/latest",
                       "application/vnd.github+json", detail);
    if (code != 200) {
        setError(code == 404 ? String("Auf GitHub gibt es noch kein Release")
                 : code < 0 ? String("GitHub nicht erreichbar (") + detail + ")"
                 : String("GitHub antwortet mit Fehler ") + code);
        http.end();
        return false;
    }

    JsonDocument filter;
    filter["tag_name"] = true;
    filter["assets"][0]["name"] = true;
    filter["assets"][0]["browser_download_url"] = true;
    JsonDocument doc;
    DeserializationError err = deserializeJson(doc, http.getStream(), DeserializationOption::Filter(filter));
    http.end();
    client.stop();
    if (err) {
        setError(String("Antwort von GitHub unlesbar (") + err.c_str() + ")");
        return false;
    }

    String fwUrl, fsUrl;
    for (JsonObject a : doc["assets"].as<JsonArray>()) {
        String n = a["name"] | "";
        if (n.endsWith("-firmware.bin"))      fwUrl = a["browser_download_url"] | "";
        else if (n.endsWith("-littlefs.bin")) fsUrl = a["browser_download_url"] | "";
    }
    GhLock l;
    gh.latest = doc["tag_name"] | "";
    gh.fwUrl = fwUrl;
    gh.fsUrl = fsUrl;
    gh.state = GH_INSTALLING;
    gh.error = "";
    Serial.printf("GitHub-Update: neuestes Release %s (installiert: %s)\n", gh.latest.c_str(), FW_VERSION);
    return true;
}

// ------------------------------------------------------------
// Install: download one file and write it with the Update library
// ------------------------------------------------------------
static bool downloadAndWrite(const String &url, bool fs) {
    {
        GhLock l;
        gh.state = GH_INSTALLING;
        gh.phase = fs ? "fs" : "firmware";
        gh.progress = 0;
    }
    const char *what = fs ? "Oberfläche" : "Firmware";
    WiFiClientSecure client;
    HTTPClient http;
    String detail;
    int code = openUrl(client, http, url, nullptr, detail);
    if (code != 200) {
        setError(String(what) + ": Download fehlgeschlagen (" + (code < 0 ? detail : String(code)) + ")");
        http.end();
        return false;
    }
    int total = http.getSize();
    if (total <= 0) {
        setError(String(what) + ": Größe unbekannt");
        http.end();
        return false;
    }
    if (fs) {
        // A file system image always has exactly the size of the partition
        const esp_partition_t *p = esp_partition_find_first(ESP_PARTITION_TYPE_DATA, ESP_PARTITION_SUBTYPE_DATA_SPIFFS, nullptr);
        if (!p || (size_t)total != p->size) {
            setError(String("Das Dateisystem im Release (") + total / 1024 + " KB) passt nicht zur Speicheraufteilung (" +
                     (p ? p->size / 1024 : 0) + " KB)");
            http.end();
            return false;
        }
    }

    otaBeginUpdate(fs);
    if (!Update.begin(total, fs ? U_SPIFFS : U_FLASH)) {
        setError(String(what) + ": " + Update.errorString());
        http.end();
        return false;
    }

    WiFiClient *stream = http.getStreamPtr();
    const size_t BUF = 2048;   // on the heap only during the download (see partition_migrate.cpp)
    std::unique_ptr<uint8_t[]> buf(new (std::nothrow) uint8_t[BUF]);
    if (!buf) {
        setError(String(what) + ": kein Speicher");
        Update.abort();
        http.end();
        return false;
    }
    int done = 0;
    unsigned long lastData = millis();
    while (done < total) {
        size_t avail = stream->available();
        if (!avail) {
            if (!stream->connected()) break;
            if (millis() - lastData > 30000) break;   // nothing for 30 s → give up
            delay(10);
            continue;
        }
        int n = stream->readBytes(buf.get(), min(avail, BUF));
        if (n <= 0) continue;
        if (Update.write(buf.get(), n) != (size_t)n) {
            setError(String(what) + " schreiben: " + Update.errorString());
            Update.abort();
            http.end();
            return false;
        }
        done += n;
        lastData = millis();
        GhLock l;
        gh.progress = (uint64_t)done * 100 / total;
    }
    http.end();
    if (done < total) {
        Update.abort();
        setError(String(what) + ": Verbindung abgebrochen bei " + (done * 100 / total) + " %");
        return false;
    }
    if (!Update.end(true)) {   // checks the image (firmware: header + SHA-256) before activating it
        setError(String(what) + " prüfen: " + Update.errorString());
        return false;
    }
    Serial.printf("GitHub-Update: %s fertig (%d Bytes)\n", what, done);
    return true;
}

// A few tries per step: the Wi-Fi may drop out briefly
static bool retry(std::function<bool()> step) {
    for (int i = 0; i < GH_ATTEMPTS; i++) {
        if (i) {
            Serial.printf("GitHub-Update: neuer Versuch (%d)\n", i + 1);
            delay(3000);
        }
        if (step()) return true;
    }
    return false;
}

static void saveError(const String &msg) {
    Preferences p;
    if (!p.begin(GH_NVS, false)) return;
    p.putString("error", msg.substring(0, 300));
    p.end();
}

// ------------------------------------------------------------
// Update mode: runs right after the restart
// ------------------------------------------------------------
static void updateModeTask(void *) {
    unsigned long t0 = millis();
    while (WiFi.status() != WL_CONNECTED && millis() - t0 < 60000) delay(500);

    bool ok = false;
    if (WiFi.status() != WL_CONNECTED) {
        setError("Kein Internet: der Controller ist nicht mit einem WLAN verbunden");
    } else if (retry(checkLatest)) {
        String fwUrl, fsUrl;
        {
            GhLock l;
            fwUrl = gh.fwUrl;
            fsUrl = gh.fsUrl;
        }
        if (fwUrl.isEmpty()) {
            setError("Im neuesten Release fehlt die Datei *-firmware.bin");
        } else if (retry([&] { return downloadAndWrite(fwUrl, false); })) {
            // Firmware first: if it fails, the old one simply keeps running. The UI comes
            // second; if only that fails, the update page (part of the firmware) still works.
            if (fsUrl.isEmpty()) setError("Firmware installiert, aber im Release fehlt die Oberfläche (*-littlefs.bin)");
            else ok = retry([&] { return downloadAndWrite(fsUrl, true); });
        }
    }
    String err;
    {
        GhLock l;
        if (ok) {
            gh.state = GH_DONE;
            gh.progress = 100;
        }
        err = gh.error;
    }
    if (!ok) saveError(err);
    Serial.println(ok ? "GitHub-Update: fertig, Neustart" : "GitHub-Update: fehlgeschlagen, Neustart");
    scheduleRestart(3000);
    vTaskDelete(nullptr);
}

bool githubUpdatePending() {
    Preferences p;
    if (!p.begin(GH_NVS, false)) return false;
    bool pending = p.getBool("pending", false);
    if (pending) p.putBool("pending", false);
    lastError = p.getString("error", "");
    if (lastError.length()) p.remove("error");   // shown once (this session)
    p.end();
    updateMode = pending;
    return pending;
}

bool githubUpdateMode() { return updateMode; }

void runGithubUpdateMode() {
    Serial.println("GitHub-Update: Update-Modus");
    lastError = "";
    {
        GhLock l;
        gh.state = GH_INSTALLING;
    }
    scheduleRestart(GH_MODE_TIMEOUT_MS);   // safety net if something hangs
    // Core 1 at low priority (the effect task doesn't run in update mode);
    // the TLS handshake needs a big stack
    xTaskCreatePinnedToCore(updateModeTask, "ghUpdate", 12288, nullptr, 1, nullptr, 1);
}

// Why the controller last started (shown on the System page if it was a crash)
static const char *resetReasonName(esp_reset_reason_t r) {
    switch (r) {
        case ESP_RST_POWERON:  return "poweron";
        case ESP_RST_SW:       return "restart";
        case ESP_RST_PANIC:    return "crash";
        case ESP_RST_INT_WDT:  return "watchdog";       // interrupt watchdog
        case ESP_RST_TASK_WDT: return "watchdog-task";  // a task didn't yield
        case ESP_RST_WDT:      return "watchdog-rtc";   // other (RTC) watchdog
        case ESP_RST_BROWNOUT: return "brownout";
        case ESP_RST_EXT:      return "reset";
        default:               return "other";
    }
}

// ------------------------------------------------------------
// Routes
// ------------------------------------------------------------
void setupGithubUpdate() {
    ghMutex = xSemaphoreCreateMutex();
    File f = LittleFS.open("/version.txt", "r");
    if (f) {
        uiVersion = f.readString();
        uiVersion.trim();
        f.close();
    }

    server.on("/api/version", HTTP_GET, [](AsyncWebServerRequest *req) {
        JsonDocument doc;
        doc["fw"] = FW_VERSION;
        doc["ui"] = uiVersion.length() ? uiVersion : String("unbekannt");
        doc["repo"] = GITHUB_REPO;
        doc["updateMode"] = updateMode;
        if (lastError.length()) doc["lastError"] = lastError;
        // Start diagnostics: reset reason, running slot, and whether a freshly written
        // firmware failed to start (then the bootloader went back to the previous one)
        JsonObject boot = doc["boot"].to<JsonObject>();
        boot["reason"] = resetReasonName(esp_reset_reason());
        const esp_partition_t *running = esp_ota_get_running_partition();
        boot["partition"] = running ? running->label : "?";
        const esp_partition_t *invalid = esp_ota_get_last_invalid_partition();
        if (invalid) boot["rollback"] = invalid->label;
        {
            GhLock l;
            doc["state"] = GH_STATE_NAMES[gh.state];
            if (gh.latest.length()) doc["latest"] = gh.latest;
            if (gh.state == GH_ERROR) doc["error"] = gh.error;
            if (gh.state == GH_INSTALLING || gh.state == GH_DONE) {
                doc["phase"] = gh.phase;
                doc["progress"] = gh.progress;
            }
        }
        String json;
        serializeJson(doc, json);
        AsyncWebServerResponse *res = req->beginResponse(200, "application/json", json);
        res->addHeader("Cache-Control", "no-store");
        req->send(res);
    });

    // Note the job and restart: the download runs right after the start (update mode)
    server.on("/api/update/install", HTTP_POST, [](AsyncWebServerRequest *req) {
        if (!adminAuthorized(req)) return;
        if (updateMode || state.otaActive) { req->send(409, "text/plain", "Läuft bereits"); return; }
        Preferences p;
        if (!p.begin(GH_NVS, false) || !p.putBool("pending", true)) {
            req->send(500, "text/plain", "Speichern fehlgeschlagen");
            return;
        }
        p.remove("error");
        p.end();
        Serial.println("GitHub-Update: angefordert, Neustart in den Update-Modus");
        AsyncWebServerResponse *res = req->beginResponse(202, "text/plain", "Neustart in den Update-Modus");
        res->addHeader("Connection", "close");
        req->send(res);
        scheduleRestart(1500);
    });
}
