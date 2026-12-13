
#include <WiFi.h>
#include <ping/ping_sock.h>
#include "state.h"
#include "wifi.h"

extern ControllerState state;

#define WIFI_CONNECT_TIMEOUT_MS  8000   // Wait this long for Wi-Fi at startup
#define WIFI_RETRY_MS           30000   // Without connection retry every 30 s
#define WIFI_AP_FALLBACK_MS     60000   // This long without Wi-Fi before the hotspot turns on

static bool apActive = false;
static unsigned long lastAttempt = 0;
static bool paused = false;   // Wi-Fi search paused while the hotspot is in use
static unsigned long lostSince = 0;

// --- Link watchdog ---
// Under load the web server's stuck connections can eat the internal RAM the Wi-Fi driver
// sends from: the radio goes silent while the ESP still counts as connected, and only
// the router's deauth (minutes later) ends it. So ping the router; if it stops answering,
// reconnect ourselves – dropping the link also frees the stuck connections' memory.
#define LINK_PING_INTERVAL_MS  5000
#define LINK_DEAD_MS          15000
static esp_ping_handle_t linkPing = nullptr;
static uint32_t linkPingGw = 0;
static volatile unsigned long lastPong = 0;
static volatile bool pongSeen = false;   // only watch routers that answer pings at all

static void onPong(esp_ping_handle_t, void *) {
    lastPong = millis();
    pongSeen = true;
}

static void stopLinkPing() {
    if (!linkPing) return;
    esp_ping_stop(linkPing);
    esp_ping_delete_session(linkPing);
    linkPing = nullptr;
}

static void startLinkPing(uint32_t gw) {
    stopLinkPing();
    esp_ping_config_t cfg = ESP_PING_DEFAULT_CONFIG();
    cfg.target_addr.type = IPADDR_TYPE_V4;
    cfg.target_addr.u_addr.ip4.addr = gw;
    cfg.count = ESP_PING_COUNT_INFINITE;
    cfg.interval_ms = LINK_PING_INTERVAL_MS;
    cfg.timeout_ms = 2000;
    esp_ping_callbacks_t cbs = {};
    cbs.on_ping_success = onPong;
    if (esp_ping_new_session(&cfg, &cbs, &linkPing) != ESP_OK) { linkPing = nullptr; return; }
    linkPingGw = gw;
    lastPong = millis();
    pongSeen = false;
    esp_ping_start(linkPing);
}

static void startAP() {
    // With saved Wi-Fi: AP+STA so it can keep connecting in the background
    WiFi.mode(state.wifi_ssid.length() > 0 ? WIFI_AP_STA : WIFI_AP);
    WiFi.softAP(AP_SSID, apPassword());
    apActive = true;

    Serial.print("Hotspot aktiv: ");
    Serial.print(AP_SSID);
    Serial.print("  IP: ");
    Serial.println(WiFi.softAPIP());
}

static void stopAP() {
    WiFi.softAPdisconnect(true);
    WiFi.mode(WIFI_STA);
    apActive = false;
    Serial.println("Hotspot aus (WLAN verbunden)");
}

#define WIFI_PREFER_MIN_RSSI -80   // an access point without WPA/WPA2 mixed mode is preferred from here

// Several access points with this name: prefer one without the WPA/WPA2 mixed mode (with it,
// old FRITZ!Boxes left the ESP32 "connected" but unreachable for minutes: the key for direct
// traffic failed, broadcasts still worked). Else the strongest. false = name not found.
static bool pickAP(uint8_t *bssid, int32_t &channel) {
    int n = WiFi.scanNetworks(false, false);   // blocking, ~2–3 s
    int best = -1, bestClean = -1;
    for (int i = 0; i < n; i++) {
        if (WiFi.SSID(i) != state.wifi_ssid) continue;
        wifi_auth_mode_t a = WiFi.encryptionType(i);
        bool mixed = a == WIFI_AUTH_WPA_WPA2_PSK || a == WIFI_AUTH_WPA_PSK;
        Serial.printf("  gefunden: %s Kanal %d, %d dBm%s\n", WiFi.BSSIDstr(i).c_str(), WiFi.channel(i),
                      WiFi.RSSI(i), mixed ? ", WPA-Mischmodus" : "");
        if (best < 0 || WiFi.RSSI(i) > WiFi.RSSI(best)) best = i;
        if (!mixed && WiFi.RSSI(i) >= WIFI_PREFER_MIN_RSSI &&
            (bestClean < 0 || WiFi.RSSI(i) > WiFi.RSSI(bestClean))) bestClean = i;
    }
    int pick = bestClean >= 0 ? bestClean : best;
    if (pick >= 0) {
        memcpy(bssid, WiFi.BSSID(pick), 6);
        channel = WiFi.channel(pick);
        Serial.printf("WLAN-Zugangspunkt %s (Kanal %d, %d dBm%s)\n", WiFi.BSSIDstr(pick).c_str(),
                      channel, WiFi.RSSI(pick), pick == bestClean ? ", ohne WPA-Mischmodus" : "");
    }
    WiFi.scanDelete();
    return pick >= 0;
}

static void connectSTA() {
    uint8_t bssid[6];
    int32_t channel = 0;
    bool found = pickAP(bssid, channel);
    lastAttempt = millis();
    if (found) {
        WiFi.begin(state.wifi_ssid.c_str(), state.wifi_pass.c_str(), channel, bssid);
    } else {
        // Not seen in the scan (hidden network?): search all channels, take the strongest
        WiFi.setScanMethod(WIFI_ALL_CHANNEL_SCAN);
        WiFi.setSortMethod(WIFI_CONNECT_AP_BY_SIGNAL);
        WiFi.begin(state.wifi_ssid.c_str(), state.wifi_pass.c_str());
    }
    // No Wi-Fi power save: in modem sleep the ESP misses broadcasts from the router (ARP
    // "who has …", mDNS) – it stays "connected" but nobody reaches it, not even by ping.
    // The controller runs on a power supply anyway.
    WiFi.setSleep(false);
}

void setupWiFi() {

    Serial.println("Starte WLAN...");
    WiFi.persistent(false);       // Don't additionally store the credentials in the ESP's internal flash
    WiFi.setAutoReconnect(true);  // the ESP handles short dropouts itself
    // Log why the router dropped us (diagnosis of dropouts; reason codes: esp_wifi_types.h)
    WiFi.onEvent([](WiFiEvent_t, WiFiEventInfo_t info) {
        Serial.printf("WLAN getrennt, Grund %u\n", info.wifi_sta_disconnected.reason);
    }, ARDUINO_EVENT_WIFI_STA_DISCONNECTED);

    // No credentials saved → start AP
    if (state.wifi_ssid.length() == 0) {
        Serial.println("Keine WLAN-Daten gespeichert → Starte Access Point");
        startAP();
        return;
    }

    // Connect to the saved Wi-Fi
    Serial.printf("Verbinde mit WLAN: %s\n", state.wifi_ssid.c_str());

    WiFi.mode(WIFI_STA);
    connectSTA();

    unsigned long start = millis();
    while (WiFi.status() != WL_CONNECTED && millis() - start < WIFI_CONNECT_TIMEOUT_MS) {
        delay(200);
        Serial.print(".");
    }

    if (WiFi.status() == WL_CONNECTED) {
        Serial.println("\nWLAN verbunden!");
        Serial.print("IP: ");
        Serial.println(WiFi.localIP());
    } else {
        Serial.println("\nWLAN fehlgeschlagen → Starte Access Point, versuche es im Hintergrund weiter");
        lostSince = millis();
        startAP();
    }
}

void handleWiFi() {
    if (state.wifi_ssid.length() == 0) return; // Hotspot-only operation, nothing to do

    unsigned long now = millis();

    if (WiFi.status() == WL_CONNECTED) {
        if (lostSince) {
            Serial.print("WLAN (wieder) verbunden, IP: ");
            Serial.println(WiFi.localIP());
            lostSince = 0;
        }
        // Only turn off the hotspot once nobody is connected through it
        if (apActive && WiFi.softAPgetStationNum() == 0) stopAP();
        uint32_t gw = (uint32_t)WiFi.gatewayIP();
        if (gw && (!linkPing || gw != linkPingGw)) startLinkPing(gw);
        // Signed: the ping task may set lastPong after "now" was read
        long silent = (long)(now - lastPong);
        if (pongSeen && silent > LINK_DEAD_MS) {
            Serial.printf("WLAN: Router antwortet seit %ld s nicht → neu verbinden\n", silent / 1000);
            stopLinkPing();
            WiFi.disconnect();
            connectSTA();
        }
        return;
    }

    // No connection
    stopLinkPing();   // restarted after reconnecting, with a fresh clock
    if (!lostSince) {
        lostSince = now;
        Serial.println("WLAN-Verbindung verloren");
    }
    if (!apActive && now - lostSince > WIFI_AP_FALLBACK_MS) startAP();
    // Someone is using the hotspot (e.g. to enter new Wi-Fi data): searching for the
    // home network would hop channels and throw them out, so leave the radio alone.
    if (apActive && WiFi.softAPgetStationNum() > 0) {
        if (!paused) {
            Serial.println("Hotspot in Benutzung → WLAN-Suche pausiert");
            WiFi.disconnect();
            paused = true;
        }
        lastAttempt = now;
        return;
    }
    paused = false;
    if (now - lastAttempt > WIFI_RETRY_MS) {
        Serial.println("Versuche WLAN neu zu verbinden …");
        WiFi.disconnect();
        connectSTA();
    }
}
