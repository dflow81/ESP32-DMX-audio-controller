#include <deque>
#include <lwip/tcp.h>
#include <lwip/priv/tcpip_priv.h>
#include "web.h"
#include "web_util.h"
#include "state.h"
#include "pads.h"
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
#include <rom/crc.h>

// Web server definition
AsyncWebServer server(80);  
AsyncWebSocket ws("/ws");   // Live status (level, beat, drop, BPM) to the browsers

volatile unsigned long lastChangeTime = 0;
volatile bool configDirty = false;
volatile bool configSaveNow = false;


// --- Web files: the browser must always get the current version after an update ---
// The ETag is a checksum over all files of the file system, computed once at boot
// (a file system update always restarts the ESP). With "no-cache" the browser asks
// every time and gets a short 304 as long as nothing has changed.
static String fsEtag;
static bool fsZipped = false;   // image built by gzip_fs.py: every web file exists as "<file>.gz" only

static void computeFsEtag() {
    uint32_t crc = 0;
    uint8_t buf[512];
    File root = LittleFS.open("/");
    for (File f = root.openNextFile(); f; f = root.openNextFile()) {
        crc = crc32_le(crc, (const uint8_t *)f.name(), strlen(f.name()));
        size_t n;
        while ((n = f.read(buf, sizeof(buf))) > 0) crc = crc32_le(crc, buf, n);
        f.close();
    }
    char tag[16];
    snprintf(tag, sizeof(tag), "\"%08lx\"", (unsigned long)crc);
    fsEtag = tag;
    // Decided once: asking LittleFS for a missing file logs an error line each time (slow)
    fsZipped = LittleFS.exists("/index.html.gz");
}

// At most this many files are sent at once; further requests wait (paused) instead of
// failing. Each running file response holds ~5 KB of internal RAM – a browser opens
// 6 connections per page, so two devices opening the page at once ran the RAM dry.
// All of this runs in the web server task (handlers and disconnect callbacks).
#define WEB_MAX_FILE_SENDS  2
#define WEB_MAX_FILE_QUEUE 24
struct QueuedFile {
    AsyncWebServerRequestPtr req;
    const char *path;   // string literals only
    const char *type;
};
// Every web file (pages and their scripts): served via sendWebFile
static const char *const WEB_FILES[][3] = {   // URL, file, type
    {"/", "/index.html", "text/html"}, {"/wifi", "/wifi.html", "text/html"},
    {"/dmxconfig", "/dmxconfig.html", "text/html"}, {"/mh", "/moving_head.html", "text/html"},
    {"/monitor", "/monitor.html", "text/html"}, {"/lauflicht", "/lauflicht.html", "text/html"},
    {"/pads", "/pads.html", "text/html"}, {"/moving_head.html", "/moving_head.html", "text/html"},
    {"/style.css", "/style.css", "text/css"}, {"/index.js", "/index.js", "application/javascript"},
    {"/i18n.js", "/i18n.js", "application/javascript"}, {"/app.js", "/app.js", "application/javascript"},
    {"/nipplejs.min.js", "/nipplejs.min.js", "application/javascript"}, {"/logo.svg", "/logo.svg", "image/svg+xml"},
};

static bool isWebFileUrl(const String &url) {
    for (auto &f : WEB_FILES) if (url == f[0]) return true;
    return false;
}

static bool heapLow();

static std::deque<QueuedFile> fileQueue;
static int fileSends = 0;
static uint32_t busyHeap = 0, busyQueue = 0;   // 503s since boot, by reason

WebFileStats webFileStats() { return { fileSends, (int)fileQueue.size(), busyHeap, busyQueue }; }

static void startFileSend(AsyncWebServerRequest *req, const char *path, const char *type);

static void fileSendDone() {
    fileSends--;
    // Low RAM: wait for the next finished send – but always keep one running, so the queue moves
    while (fileSends < WEB_MAX_FILE_SENDS && !fileQueue.empty() && (fileSends == 0 || !heapLow())) {
        QueuedFile q = fileQueue.front();
        fileQueue.pop_front();
        if (auto r = q.req.lock()) startFileSend(r.get(), q.path, q.type);   // gone = client left
    }
}

static void startFileSend(AsyncWebServerRequest *req, const char *path, const char *type) {
    // The image holds the web files gzip-compressed (gzip_fs.py); plain files still work
    AsyncWebServerResponse *res = req->beginResponse(LittleFS, fsZipped ? String(path) + ".gz" : String(path), type);
    if (fsZipped) res->addHeader("Content-Encoding", "gzip");
    res->addHeader("Cache-Control", "no-cache");
    res->addHeader("ETag", fsEtag);
    fileSends++;
    req->onDisconnect(fileSendDone);   // the connection closes once the file is out
    req->send(res);
}

static void sendWebFile(AsyncWebServerRequest *req, const char *path, const char *type) {
    if (req->hasHeader("If-None-Match") && req->header("If-None-Match") == fsEtag) {
        req->send(304);
        return;
    }
    if (!LittleFS.exists(fsZipped ? String(path) + ".gz" : String(path))) { req->send(404, "text/plain", "Datei fehlt - Dateisystem hochladen"); return; }
    // A file is never refused for low RAM while another one is being sent: it waits for that
    // one (a missing script would leave the page half built; browsers don't retry them)
    if (fileSends == 0 || (fileSends < WEB_MAX_FILE_SENDS && !heapLow())) { startFileSend(req, path, type); return; }
    if (fileQueue.size() >= WEB_MAX_FILE_QUEUE) {
        busyQueue++;
        AsyncWebServerResponse *res = req->beginResponse(503, "text/plain", "busy");
        res->addHeader("Retry-After", "1");
        req->send(res);
        return;
    }
    fileQueue.push_back({req->pause(), path, type});
}

void markConfigDirty() {
    lastChangeTime = millis();
    configDirty = true;
    state.userTouched = true; // Interaction → leave standby
    state.lastUserMs = millis();
}

void markStructureChanged() {
    state.rev = state.rev + 1;
    markConfigDirty();
}

// Failed saves are retried with increasing waits (10 s, 20 s, 40 s ... max 5 min)
static unsigned long saveRetryAt = 0;
static uint8_t saveFails = 0;

// A save that was still pending when a pad was pressed and held: copied before the hold
// (the held look must never end up in the flash)
static ConfigBlobs heldBlobs;
static bool heldBlobsReady = false;

void captureSaveBeforeHold() {
    if (!configDirty && !configSaveNow) return;
    serializeConfig(heldBlobs);
    heldBlobsReady = true;
    configDirty = false;
    configSaveNow = false;
}

// Called by the effect task (holding the StateLock): copies the settings when a save is due
bool takeAutoSave(ConfigBlobs &out) {
    if (heldBlobsReady && !timerActive(saveRetryAt)) {
        out = heldBlobs;
        heldBlobsReady = false;
        return true;
    }
    if (padHeld() >= 0) return false;   // changes during the hold are saved after the release
    if (!configSaveNow && !(configDirty && (millis() - lastChangeTime > 5000))) return false;
    if (timerActive(saveRetryAt)) return false;
    configSaveNow = false;
    configDirty = false;
    serializeConfig(out);
    return true;
}

// Result of a written auto-save (holding the StateLock: takeAutoSave reads these)
static void autoSaveDone(bool ok) {
    if (ok) {
        if (saveFails) Serial.println(">>> Flash: Speichern klappt wieder");
        saveFails = 0;
        saveRetryAt = 0;
        return;
    }
    if (saveFails < 255) saveFails++;
    unsigned long wait = min(10000UL << min((int)saveFails - 1, 5), 300000UL);
    saveRetryAt = timerUntil(wait);
    configDirty = true;   // try again – the changes are still only in RAM
    Serial.printf(">>> Flash: Speichern fehlgeschlagen (%u×), neuer Versuch in %lu s\n",
                  (unsigned)saveFails, wait / 1000);
}

// The flash write (0.1–0.6 s with the journal) runs in its own task with a low priority:
// in the effect task the effects would stand still for that long (e.g. a pad pressed
// right after an edit). The newest copy wins; writeConfigBlobs never writes an older one.
static ConfigBlobs queuedBlobs;
static bool queuedReady = false;
static SemaphoreHandle_t queuedMutex = nullptr;
static TaskHandle_t saveTaskHandle = nullptr;

static void saveTask(void *) {
    for (;;) {
        ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
        for (;;) {
            ConfigBlobs b;
            xSemaphoreTake(queuedMutex, portMAX_DELAY);
            bool have = queuedReady;
            if (have) {
                b = std::move(queuedBlobs);
                queuedReady = false;
            }
            xSemaphoreGive(queuedMutex);
            if (!have) break;
            bool ok = writeConfigBlobs(b);
            StateLock lock;
            autoSaveDone(ok);
        }
    }
}

void startSaveTask() {
    if (saveTaskHandle) return;
    queuedMutex = xSemaphoreCreateMutex();
    xTaskCreatePinnedToCore(saveTask, "saveTask", 6144, nullptr, PRIO_SAVE, &saveTaskHandle, CORE_LIGHT);
}

// Called by the effect task after the StateLock: hands the copy to the save task
void finishAutoSave(ConfigBlobs &b) {
    if (!saveTaskHandle) {   // not started (e.g. update mode): write right here
        bool ok = writeConfigBlobs(b);
        StateLock lock;
        autoSaveDone(ok);
        return;
    }
    xSemaphoreTake(queuedMutex, portMAX_DELAY);
    queuedBlobs = std::move(b);
    queuedReady = true;
    xSemaphoreGive(queuedMutex);
    xTaskNotifyGive(saveTaskHandle);
}

// Collects a request body that may arrive in several chunks.
// Returns the complete body once the last chunk is there, otherwise nullptr.
// On errors it responds directly and also returns nullptr.
const char* collectBody(AsyncWebServerRequest *req, uint8_t *data, size_t len,
                               size_t index, size_t total, size_t maxLen) {
    // Body handlers run before the middleware → check login and header here
    // (the middleware then answers 401/403 once the body is complete)
    if (!addressOk(req) || !loginOk(req) || !apiHeaderOk(req)) return nullptr;
    if (total == 0 || total > maxLen) {
        if (index == 0) req->send(413, "text/plain", "Body zu groß");
        return nullptr;
    }
    if (index == 0) req->_tempObject = malloc(total);
    if (!req->_tempObject) {
        if (index == 0) req->send(500, "text/plain", "Kein Speicher");
        return nullptr;
    }
    // The library passes on everything that arrives, even beyond Content-Length:
    // never write past the buffer, and hand out the body exactly once
    if (index >= total) return nullptr;
    if (index + len > total) len = total - index;
    memcpy((uint8_t*)req->_tempObject + index, data, len);
    if (index + len < total) return nullptr; // Wait for more chunks
    return (const char*)req->_tempObject;
}

String buildStatusJson(bool beat) {
    JsonDocument doc;
    {
        // Current effect + preset so that all browsers show the right selection –
        // even when auto show, cue list, buttons etc. switched
        StateLock lock;
        doc["effect"] = state.currentEffect;
        doc["preset"] = state.activePreset;
        // Active pads (Live page: warning with "Ausrasten")
        JsonArray pads = doc["pads"].to<JsonArray>();
        uint32_t lit = 0;
        for (int i = 0; i < PAD_COUNT; i++) {
            if (!padLit(i)) continue;
            lit |= 1u << i;
            pads.add(state.pads[i].name.length() ? state.pads[i].name : "Taste " + String(i + 1));
        }
        // Fingerprint of everything /api/pads shows: the pad page reloads only when it changes
        int32_t sig[] = { (int32_t)lit, (int32_t)state.padRev, state.lastRoomSent, padHeld(),
                          padLightLocked(), state.master, state.blackout, state.mqttConnected, state.dropEnabled };
        doc["padSig"] = crc32_le(0, (const uint8_t *)sig, sizeof(sig));
    }
    doc["level"]  = constrain(state.level / max(1.0, state.refLevel), 0.0, 1.0);
    doc["beat"]   = beat;
    doc["drop"]   = state.drop;
    doc["bpm"]    = (isnan(state.bpm) || state.bpm < 10) ? 0 : (int)state.bpm;
    doc["beatStrength"] = roundf(state.beatStrength * 100) / 100;
    doc["master"] = state.master;
    doc["blackout"] = state.blackout;
    doc["bpmLocked"] = state.bpmLocked;
    doc["netActive"] = netInputActive();
    doc["standby"]   = state.standbyActive;
    doc["scheduleDark"] = state.scheduleDark && !state.scheduleOverride;
    doc["energy"]    = state.musicEnergy;
    doc["sync"]      = state.syncRole;
    doc["syncRx"]    = state.syncReceiving;
    doc["mqtt"]      = state.mqttConnected;
    doc["rev"]       = state.rev;
    doc["saveError"] = state.saveError;
    doc["loadWarning"] = state.loadWarning;
    doc["cueRunning"] = state.cueRunning;
    doc["cueIndex"]  = state.cueIndex;
    unsigned long now = millis();
    doc["fog"] = state.fogChannel > 0 &&
                 (timerActive(state.fogUntil, now) || timerActive(state.manualFogUntil, now));
    JsonArray spec = doc["spec"].to<JsonArray>();
    for (int i = 0; i < 16; i++) spec.add(state.spectrum[i]);

    String json;
    serializeJson(doc, json);
    return json;
}

void handleLiveStatus() {
    static unsigned long lastPush = 0, lastCleanup = 0;
    static uint32_t lastBeatCount = 0;
    static bool lastDrop = false, lastBlackout = false;

    unsigned long now = millis();
    if (now - lastCleanup > 1000) {
        ws.cleanupClients(); // clean up disconnected browsers
        lastCleanup = now;
    }
    if (ws.count() == 0) return;

    uint32_t beats = state.beatCount;
    bool beat = beats != lastBeatCount;
    bool changed = beat || state.drop != lastDrop || state.blackout != lastBlackout;
    if (!changed && now - lastPush < 100) return;

    // Each browser gets its own queue: one that is stuck (weak Wi-Fi, tab asleep) only
    // misses updates itself; when its queue is full it is disconnected and reconnects.
    ws.textAll(buildStatusJson(beat));
    lastPush = now;
    lastBeatCount = beats;
    lastDrop = state.drop;
    lastBlackout = state.blackout;
}

// Appends a preset as JSON object (for /api/presets)
void presetToJson(JsonArray arr, int id, const Preset &p) {
    JsonObject o = arr.add<JsonObject>();
    o["id"]     = id;
    o["name"]   = p.name;
    o["effect"] = p.effect;
    char hex[8];
    snprintf(hex, sizeof(hex), "#%02x%02x%02x", p.r, p.g, p.b);
    o["color"]  = hex;
    o["speed"]  = p.timerSpeed;
    o["master"] = p.master;
    o["energy"] = p.energy;
}

bool apiHeaderOk(AsyncWebServerRequest *req) {
    return req->hasHeader(API_HEADER);
}

bool loginOk(AsyncWebServerRequest *req) {
    return !authActive() || req->authenticate(state.authUser.c_str(), state.authPass.c_str());
}

bool adminLoginOk(AsyncWebServerRequest *req) {
    return authActive() ? loginOk(req) : req->authenticate(OTA_USER, otaPassword());
}

bool adminAuthorized(AsyncWebServerRequest *req) {
    if (adminLoginOk(req)) return true;
    req->requestAuthentication();
    return false;
}

// Protection against DNS rebinding: a foreign web page could point its own domain name at the
// controller's address and then use the controller like a page of its own (the browser would
// treat it as the same origin). So only accept requests addressed to the controller by IP or by
// its own name (dmx-controller.local, or the name the router gives it, e.g. …fritz.box).
static bool nameAllowed(String host) {
    host.trim();
    host.toLowerCase();
    if (host.startsWith("[")) return true;                     // IPv6 address
    int colon = host.indexOf(':');
    if (colon >= 0) host.remove(colon);                        // port
    if (host.endsWith(".")) host.remove(host.length() - 1);
    if (host.isEmpty()) return true;                           // old clients without Host header
    IPAddress ip;
    bool digitsOnly = true;
    for (char c : host) if (!isdigit((unsigned char)c) && c != '.') { digitsOnly = false; break; }
    if (digitsOnly) return ip.fromString(host);                // IPv4 address

    int dot = host.indexOf('.');
    String label = dot < 0 ? host : host.substring(0, dot);
    String domain = dot < 0 ? String() : host.substring(dot + 1);
    String dhcpName = WiFi.getHostname() ? String(WiFi.getHostname()) : String();
    dhcpName.toLowerCase();
    if (label != OTA_HOSTNAME && (dhcpName.isEmpty() || label != dhcpName)) return false;
    static const char *const LOCAL_DOMAINS[] = {"", "local", "fritz.box", "box", "lan", "home",
                                                "home.arpa", "localdomain", "speedport.ip"};
    for (const char *d : LOCAL_DOMAINS) if (domain == d) return true;
    return false;
}

// Origin header ("http://host:port") of a request from a web page – must be one of our own addresses
static bool originAllowed(const String &origin) {
    int start = origin.indexOf("://");
    if (start < 0) return false;                               // also "null" (sandboxed page, file://)
    String host = origin.substring(start + 3);
    int slash = host.indexOf('/');
    if (slash >= 0) host.remove(slash);
    return nameAllowed(host);
}

bool addressOk(AsyncWebServerRequest *req) {
    if (!nameAllowed(req->host())) return false;
    return !req->hasHeader("Origin") || originAllowed(req->header("Origin"));
}

// Below this much free internal RAM new requests get a short 503: the Wi-Fi driver
// sends from the same memory, and once it runs dry the radio goes silent
// (see the link watchdog in wifi.cpp).
#define WEB_MIN_INTERNAL_HEAP  12000

static bool heapLow() {
    return heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT) < WEB_MIN_INTERNAL_HEAP;
}

// Each TCP connection may otherwise queue TCP_SND_BUF (5.7 KB) of unsent data, which the
// Wi-Fi driver copies once more: a browser's 6 parallel downloads per device were enough
// to run the internal RAM dry. lwIP lowers snd_buf on every write and raises it by what
// gets acknowledged, so lowering it before the first write caps that connection for good.
#define WEB_SND_BUF  (2 * TCP_MSS)

struct SndBufCall {
    struct tcpip_api_call_data call;   // must be first
    AsyncClient *client;
};

// Runs in the lwIP thread: AsyncTCP clears the client's pcb there when the connection
// dies, and the client itself is only deleted by the web task, which waits for this call.
static err_t capSndBuf(struct tcpip_api_call_data *c) {
    tcp_pcb *pcb = ((SndBufCall *)c)->client->pcb();
    if (!pcb) return ERR_OK;
    // Only fresh connections (nothing sent yet) – otherwise the bookkeeping would break
    if (pcb->state == ESTABLISHED && pcb->snd_buf > WEB_SND_BUF && pcb->snd_buf == TCP_SND_BUF &&
        !pcb->unsent && !pcb->unacked)
        pcb->snd_buf = WEB_SND_BUF;
    return ERR_OK;
}

void setupWeb() {
    server.addMiddleware([](AsyncWebServerRequest *req, ArMiddlewareNext next) {
        if (req->client()) {
            SndBufCall c;
            c.client = req->client();
            tcpip_api_call(capSndBuf, &c.call);
        }
        next();
    });

    server.addMiddleware([](AsyncWebServerRequest *req, ArMiddlewareNext next) {
        // Web files wait in the file queue instead (sendWebFile)
        if (heapLow() && !(req->method() == HTTP_GET && isWebFileUrl(req->url()))) {
            busyHeap++;
            AsyncWebServerResponse *res = req->beginResponse(503, "text/plain", "busy");
            res->addHeader("Retry-After", "1");
            req->send(res);
            return;
        }
        next();
    });

    // Wrong address (see nameAllowed) → refuse before anything else.
    // The Origin check also covers the WebSocket, which browsers open from any page.
    server.addMiddleware([](AsyncWebServerRequest *req, ArMiddlewareNext next) {
        if (!addressOk(req)) {
            req->send(403, "text/plain", "Unbekannte Adresse");
            return;
        }
        next();
    });

    // Password protection for everything (pages, APIs, WebSocket) – only when enabled.
    // Basic auth, because browsers reliably send it with the WebSocket too.
    server.addMiddleware([](AsyncWebServerRequest *req, ArMiddlewareNext next) {
        if (authActive() && req->url() != "/partinfo" &&
            !req->authenticate(state.authUser.c_str(), state.authPass.c_str())) {
            req->requestAuthentication(AsyncAuthType::AUTH_BASIC, "DMX-Controller");
            return;
        }
        next();
    });

    // CSRF protection: API calls only with the header set by our own pages.
    // Exception: the backup download is a plain link (and a foreign page can't read it).
    server.addMiddleware([](AsyncWebServerRequest *req, ArMiddlewareNext next) {
        const String &url = req->url();
        bool api = url.startsWith("/api/") || (url == "/update" && req->method() == HTTP_POST);
        if (api && url != "/api/backup" && !apiHeaderOk(req)) {
            req->send(403, "text/plain", "Fehlender Header " API_HEADER);
            return;
        }
        next();
    });

    // --- Static files (local on the ESP32) ---
    computeFsEtag();
    for (auto &f : WEB_FILES) {
        const char *path = f[1], *type = f[2];
        server.on(f[0], HTTP_GET, [path, type](AsyncWebServerRequest *req){ sendWebFile(req, path, type); });
    }

    // API: live status (incl. audio data for the UI)
    // (fallback if the WebSocket is not connected)
    server.on("/api/status", HTTP_GET, [](AsyncWebServerRequest *req){
        bool beat = (millis() - state.lastBeatMs) < 150; // "hold" briefly so the UI sees it
        req->send(200, "application/json", buildStatusJson(beat));
    });

    // Change counters only (pages without a live connection poll this every few seconds)
    server.on("/api/rev", HTTP_GET, [](AsyncWebServerRequest *req){
        char json[48];
        snprintf(json, sizeof(json), "{\"rev\":%lu,\"fixRev\":%lu}",
                 (unsigned long)state.rev, (unsigned long)state.fixRev);
        AsyncWebServerResponse *res = req->beginResponse(200, "application/json", json);
        res->addHeader("Cache-Control", "no-store");
        req->send(res);
    });

    // Routes by topic (see web_show.cpp, web_fixtures.cpp, web_system.cpp)
    registerShowRoutes();
    registerFixtureRoutes();
    registerSystemRoutes();
    registerPadRoutes();

    // WebSocket for the live status
    ws.onEvent([](AsyncWebSocket *, AsyncWebSocketClient *client, AwsEventType type,
                  void *, uint8_t *, size_t) {
        if (type == WS_EVT_CONNECT) client->setCloseClientOnQueueFull(true);
    });
    server.addHandler(&ws);

    setupOTA(); // Update page /update + ArduinoOTA

    server.begin();
    Serial.println("Webserver mit allen MH & Audio Erweiterungen gestartet.");
}
