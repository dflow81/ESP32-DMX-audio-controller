#include <Arduino.h>
#include <WiFi.h>
#include <PubSubClient.h>
#include <ArduinoJson.h>
#include "mqtt.h"
#include "state.h"
#include "pads.h"

#define MQTT_RETRY_MS      10000   // Connection attempt at most every 10 s
#define MQTT_REFRESH_MS    30000   // Resend the state at least every 30 s

static WiFiClient net;
static PubSubClient mqtt(net);
static volatile bool reconfigure = false;
static String deviceId;            // e.g. "dmx_a1b2c3"

// Effects for Home Assistant (as in the web UI)
static const char *const EFFECTS[] = {
    "static", "fade", "rainbow", "chase", "bounce", "dualwave", "pulse", "sparkle", "strobe",
    "fire", "candle", "aurora", "ocean", "sunset", "fullstrobe", "randomstrobe",
    "dimmerwave", "dimmerchase", "dimmerbounce", "disco", "disco2", "lightorgan",
    "pump", "snareflash", "basswave"
};

// Copies of the settings for this task: the web server may change the Strings in "state" at
// any time (other core) – reading them during a blocking connect() could hit freed memory.
// PubSubClient also keeps the host pointer. Only the MQTT task touches these.
static String cfgHost, cfgUser, cfgPass, cfgTopic;
static uint16_t cfgPort = 1883;
static bool cfgOn = false;

static void snapshotSettings() {
    StateLock lock;
    cfgOn = state.mqttOn;
    cfgHost = state.mqttHost;
    cfgUser = state.mqttUser;
    cfgPass = state.mqttPass;
    cfgTopic = state.mqttTopic;
    cfgPort = state.mqttPort;
}

static String topic(const char *suffix) { return cfgTopic + "/" + suffix; }

void mqttReconfigure() { reconfigure = true; }

// --- Home Assistant discovery ---
static void addDevice(JsonDocument &doc) {
    JsonObject dev = doc["device"].to<JsonObject>();
    dev["identifiers"][0] = deviceId;
    dev["name"] = "DMX Controller";
    dev["manufacturer"] = "ESP32 DMX Audio Controller";
}

static String presetNames;   // last announced preset list (re-announce on change)
static uint32_t padRevSent = 0;   // pad assignment last announced (re-announce on change)
static bool padsAnnounced = false;

// Room light commands from pads (pads.h), sent in order by the MQTT task
static QueueHandle_t roomQueue = nullptr;
static bool noteRoom(int cmd) {
    // not connected → dropped
    return state.mqttConnected && roomQueue && xQueueSend(roomQueue, &cmd, 0) == pdTRUE;
}

// One HA button per used latched pad, a sensor "Aktive Taste"; free/hold pads: entry removed
static void publishPadDiscovery() {
    String names[PAD_COUNT];
    bool show[PAD_COUNT];
    {
        StateLock lock;
        padRevSent = state.padRev;
        for (int i = 0; i < PAD_COUNT; i++) {
            const Pad &p = state.pads[i];
            show[i] = padUsed(p) && !p.hold;
            names[i] = p.name.length() ? p.name : "Taste " + String(i + 1);
        }
    }
    String json;
    for (int i = 0; i < PAD_COUNT; i++) {
        String cfg = "homeassistant/button/" + deviceId + "_pad" + String(i + 1) + "/config";
        if (!show[i]) {
            mqtt.publish(cfg.c_str(), "", true);
            continue;
        }
        JsonDocument doc;
        doc["name"] = names[i];
        doc["unique_id"] = deviceId + "_pad" + String(i + 1);
        doc["command_topic"] = topic("pad/set");
        doc["payload_press"] = String(i + 1);
        doc["availability_topic"] = topic("status");
        addDevice(doc);
        json = "";
        serializeJson(doc, json);
        mqtt.publish(cfg.c_str(), json.c_str(), true);
    }
    {
        JsonDocument doc;
        doc["name"] = "Aktive Taste";
        doc["unique_id"] = deviceId + "_pad";
        doc["state_topic"] = topic("pad");
        doc["availability_topic"] = topic("status");
        addDevice(doc);
        json = "";
        serializeJson(doc, json);
        mqtt.publish(("homeassistant/sensor/" + deviceId + "_pad/config").c_str(), json.c_str(), true);
    }
    padsAnnounced = true;
}

// What the discovery announces that can change: preset names and used chase slots
// (a change → announce again, so HA's preset and effect lists stay current)
static String discoveryKey() {
    StateLock lock;
    String key;
    for (auto &p : state.presets) key += p.name + "\n";
    for (int c = 0; c < USER_CHASES; c++) key += state.userChases[c].name.length() ? "1" : "0";
    return key;
}

static void publishDiscovery() {
    String json;

    // Light
    {
        JsonDocument doc;
        doc["name"] = "Licht";
        doc["unique_id"] = deviceId + "_light";
        doc["schema"] = "json";
        doc["state_topic"] = topic("light");
        doc["command_topic"] = topic("light/set");
        doc["availability_topic"] = topic("status");
        doc["brightness"] = true;
        doc["supported_color_modes"][0] = "rgb";
        doc["effect"] = true;
        JsonArray list = doc["effect_list"].to<JsonArray>();
        for (const char *e : EFFECTS) list.add(e);
        {
            StateLock lock;
            for (int c = 0; c < USER_CHASES; c++)
                if (state.userChases[c].name.length()) list.add("user" + String(c + 1));
        }
        addDevice(doc);
        serializeJson(doc, json);
        mqtt.publish(("homeassistant/light/" + deviceId + "/config").c_str(), json.c_str(), true);
    }

    // Preset selector
    {
        JsonDocument doc;
        doc["name"] = "Preset";
        doc["unique_id"] = deviceId + "_preset";
        doc["state_topic"] = topic("preset");
        doc["command_topic"] = topic("preset/set");
        doc["availability_topic"] = topic("status");
        JsonArray opts = doc["options"].to<JsonArray>();
        opts.add("–");
        {
            StateLock lock;
            for (auto &p : state.presets) opts.add(p.name);
        }
        presetNames = discoveryKey();
        addDevice(doc);
        json = "";
        serializeJson(doc, json);
        mqtt.publish(("homeassistant/select/" + deviceId + "_preset/config").c_str(), json.c_str(), true);
    }

    // BPM sensor
    {
        JsonDocument doc;
        doc["name"] = "BPM";
        doc["unique_id"] = deviceId + "_bpm";
        doc["state_topic"] = topic("bpm");
        doc["availability_topic"] = topic("status");
        doc["unit_of_measurement"] = "BPM";
        addDevice(doc);
        json = "";
        serializeJson(doc, json);
        mqtt.publish(("homeassistant/sensor/" + deviceId + "_bpm/config").c_str(), json.c_str(), true);
    }
}

// --- Publish state ---
static String lastLight, lastPreset, lastPad;
static int lastBpm = -1;

static void publishState(bool force) {
    JsonDocument doc;
    String preset = "–", pad = "–";
    {
        StateLock lock;
        doc["state"] = state.blackout ? "OFF" : "ON";
        doc["brightness"] = state.master;
        doc["color_mode"] = "rgb";
        doc["color"]["r"] = state.colorR;
        doc["color"]["g"] = state.colorG;
        doc["color"]["b"] = state.colorB;
        doc["effect"] = state.currentEffect;
        int ap = state.activePreset;
        if (ap >= 0 && ap < (int)state.presets.size()) preset = state.presets[ap].name;
        for (int i = 0; i < PAD_COUNT; i++) {
            const Pad &p = state.pads[i];
            if (!p.hold && padUsed(p) && padLit(i)) { pad = p.name.length() ? p.name : "Taste " + String(i + 1); break; }
        }
    }
    String light;
    serializeJson(doc, light);
    if (force || light != lastLight) { mqtt.publish(topic("light").c_str(), light.c_str(), true); lastLight = light; }
    if (force || preset != lastPreset) { mqtt.publish(topic("preset").c_str(), preset.c_str(), true); lastPreset = preset; }
    if (force || pad != lastPad) { mqtt.publish(topic("pad").c_str(), pad.c_str(), true); lastPad = pad; }
    int bpm = (state.bpm < 10) ? 0 : (int)roundf(state.bpm);
    if (force || bpm != lastBpm) { mqtt.publish(topic("bpm").c_str(), String(bpm).c_str(), true); lastBpm = bpm; }
}

// --- Commands from Home Assistant ---
static void onMessage(char *t, byte *payload, unsigned int len) {
    String tp(t);
    String msg;
    msg.reserve(len);
    for (unsigned int i = 0; i < len; i++) msg += (char)payload[i];

    StateLock lock;
    if (tp == topic("light/set")) {
        JsonDocument doc;
        if (deserializeJson(doc, msg)) return;
        if (doc["state"].is<const char*>()) state.blackout = (doc["state"].as<String>() == "OFF");
        if (doc["brightness"].is<int>()) state.master = constrain((int)doc["brightness"], 0, 255);
        if (doc["color"].is<JsonObject>()) {
            state.colorR = doc["color"]["r"] | state.colorR;
            state.colorG = doc["color"]["g"] | state.colorG;
            state.colorB = doc["color"]["b"] | state.colorB;
            state.currentEffect = "static";   // as in the web UI: color → static
            state.activePreset = -1;
            state.fadeRequest = true;
        }
        if (doc["effect"].is<const char*>()) {
            state.currentEffect = doc["effect"].as<String>();
            state.activePreset = -1;
            state.fadeRequest = true;
        }
        markConfigDirty();
    } else if (tp == topic("preset/set")) {
        int idx = findPreset(msg);
        if (idx >= 0) applyPreset(idx, true);
    } else if (tp == topic("pad/set")) {
        int n = msg.toInt();   // 1…16; hold pads cannot be held from HA → ignored
        if (n >= 1 && n <= PAD_COUNT && !state.pads[n - 1].hold) padPress(n - 1);
    }
}

static void mqttTask(void *param) {
    unsigned long lastTry = 0, lastRefresh = 0;
    snapshotSettings();
    for (;;) {
        unsigned long now = millis();
        bool wanted = cfgOn && cfgHost.length() && WiFi.isConnected();

        if (reconfigure || !wanted) {
            reconfigure = false;
            if (mqtt.connected()) {
                mqtt.publish(topic("status").c_str(), "offline", true);
                mqtt.disconnect();
            }
            state.mqttConnected = false;
            lastTry = 0;
            // Take over new settings only now, after "offline" went out on the old topic
            snapshotSettings();
            wanted = cfgOn && cfgHost.length() && WiFi.isConnected();
            if (!wanted) { vTaskDelay(pdMS_TO_TICKS(1000)); continue; }
        }

        if (!mqtt.connected()) {
            state.mqttConnected = false;
            if (lastTry == 0 || now - lastTry > MQTT_RETRY_MS) {
                lastTry = now;
                mqtt.setServer(cfgHost.c_str(), cfgPort);
                bool ok = cfgUser.length()
                    ? mqtt.connect(deviceId.c_str(), cfgUser.c_str(), cfgPass.c_str(),
                                   topic("status").c_str(), 0, true, "offline")
                    : mqtt.connect(deviceId.c_str(), topic("status").c_str(), 0, true, "offline");
                if (ok) {
                    Serial.println("MQTT verbunden");
                    mqtt.publish(topic("status").c_str(), "online", true);
                    mqtt.subscribe(topic("light/set").c_str());
                    mqtt.subscribe(topic("preset/set").c_str());
                    mqtt.subscribe(topic("pad/set").c_str());
                    // Nothing old from before the connection – but a dropped snapshot must be asked for again
                    int old;
                    while (roomQueue && xQueueReceive(roomQueue, &old, 0) == pdTRUE)
                        if (!(old & PAD_ROOM_RESTORE) && (old & PAD_ROOM_SNAPSHOT)) padRoomSnapLost = true;
                    publishDiscovery();
                    publishPadDiscovery();
                    publishState(true);
                    lastRefresh = now;
                    state.mqttConnected = true;
                } else {
                    Serial.printf("MQTT: Verbindung fehlgeschlagen (%d)\n", mqtt.state());
                }
            }
            vTaskDelay(pdMS_TO_TICKS(200));
            continue;
        }

        mqtt.loop();

        // Preset list or chases changed → inform Home Assistant again
        if (discoveryKey() != presetNames) publishDiscovery();
        if (state.padRev != padRevSent || !padsAnnounced) publishPadDiscovery();

        // Room light from a pad press (not retained: HA must not repeat it after its restart)
        int room;
        while (roomQueue && xQueueReceive(roomQueue, &room, 0) == pdTRUE) {
            String json = (room & PAD_ROOM_RESTORE) ? String("{\"restore\":true}")
                : "{\"brightness\":" + String(room & 0xFF) +
                  ((room & PAD_ROOM_SNAPSHOT) ? ",\"snapshot\":true}" : "}");
            bool sent = mqtt.publish(topic("room").c_str(), json.c_str(), false);
            if (!sent && !(room & PAD_ROOM_RESTORE) && (room & PAD_ROOM_SNAPSHOT)) padRoomSnapLost = true;
        }

        bool refresh = now - lastRefresh > MQTT_REFRESH_MS;
        publishState(refresh);
        if (refresh) lastRefresh = now;
        vTaskDelay(pdMS_TO_TICKS(100));
    }
}

void setupMqtt() {
    uint8_t mac[6];
    WiFi.macAddress(mac);
    char id[16];
    snprintf(id, sizeof(id), "dmx_%02x%02x%02x", mac[3], mac[4], mac[5]);
    deviceId = id;

    mqtt.setBufferSize(2048);   // Discovery with the effect list is larger than the default
    mqtt.setCallback(onMessage);
    roomQueue = xQueueCreate(8, sizeof(int));
    padRoomHook = noteRoom;
    mqtt.setSocketTimeout(2);
    xTaskCreatePinnedToCore(mqttTask, "mqttTask", 8192, NULL, 1, NULL, CORE_AUDIO);
}
