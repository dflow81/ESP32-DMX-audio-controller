// Fixtures & moving heads: DMX config, positions, channel test, find lamp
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
#include "fixture_ids.h"

// Lamp list + types from /api/saveConfig: empty string = OK, otherwise the reason
static String checkFixtureConfig(JsonDocument &doc) {
    if (!doc["fixtures"].is<JsonArray>() || !doc["fixtureTypes"].is<JsonObject>())
        return "Lampenliste oder Lampentypen fehlen";
    static const char *const OFFSETS[] = {"offsetDimmer", "offsetR", "offsetG", "offsetB", "offsetW",
                                          "offsetPan", "offsetTilt"};
    JsonObject types = doc["fixtureTypes"].as<JsonObject>();
    for (JsonPair kv : types) {
        JsonObject t = kv.value().as<JsonObject>();
        int ch = t["channels"] | 0;
        if (ch < 1 || ch > 512) return String("Typ „") + kv.key().c_str() + "“: ungültige Kanalzahl";
        auto offOk = [&](const char *k) { int o = t[k] | -1; return o >= -1 && o < ch; };
        for (const char *k : OFFSETS) if (!offOk(k)) return String("Typ „") + kv.key().c_str() + "“: Kanal außerhalb der Lampe";
        for (int e = 0; e < EXTRA_COUNT; e++)
            if (!offOk(EXTRA_OFFSET_KEYS[e])) return String("Typ „") + kv.key().c_str() + "“: Kanal außerhalb der Lampe";
    }
    for (JsonObject o : doc["fixtures"].as<JsonArray>()) {
        String name = o["name"] | "";
        JsonObject t = types[o["type"] | ""];
        if (t.isNull()) return "Lampe „" + name + "“: unbekannter Typ";
        int start = o["start"] | 0, ch = t["channels"] | 1;
        if (start < 1 || start + ch - 1 > 512) return "Lampe „" + name + "“: Adresse außerhalb 1–512";
        if (!o["id"].isNull() && !(o["id"].is<int>() && (int)o["id"] >= 0 && (int)o["id"] <= 65535))
            return "Lampe „" + name + "“: ungültige Kennung";
    }
    return "";
}

void registerFixtureRoutes() {
    // API: set an extra channel (gobo, color wheel, prism, focus) of a fixture
    server.on("/api/setExtra", HTTP_GET, [](AsyncWebServerRequest *req){
        if (!req->hasParam("id") || !req->hasParam("ch") || !req->hasParam("v")) {
            req->send(400, "text/plain", "Error");
            return;
        }
        int id = req->getParam("id")->value().toInt();
        String ch = req->getParam("ch")->value();
        int v = constrain(req->getParam("v")->value().toInt(), 0, 255);

        int e = -1;
        for (int i = 0; i < EXTRA_COUNT; i++) if (ch == EXTRA_NAMES[i]) e = i;

        StateLock lock;
        if (e < 0 || id < 0 || id >= (int)state.fixtures.size()) {
            req->send(400, "text/plain", "Error");
            return;
        }
        state.fixtures[id].extra[e] = v;
        applyFixtureExtras();
        markConfigDirty();
        req->send(200, "text/plain", "OK");
    });

    // API: find lamp – fixture id flashes white for 5 s (id=-1 stops);
    // mode=test: lamp test, runs through the colors twice (IDENTIFY_TEST_MS)
    server.on("/api/identify", HTTP_GET, [](AsyncWebServerRequest *req){
        int id = req->hasParam("id") ? req->getParam("id")->value().toInt() : -1;
        bool test = req->hasParam("mode") && req->getParam("mode")->value() == "test";
        state.identifyMode = test ? 1 : 0;
        state.identifyIndex = id;
        state.identifyUntil = timerUntil(test ? IDENTIFY_TEST_MS : 5000);
        req->send(200, "text/plain", "OK");
    });

    // API: channel test – ch=1..512, v=0..255 (ends 2 min after the last change)
    server.on("/api/testChannel", HTTP_GET, [](AsyncWebServerRequest *req){
        int ch = req->hasParam("ch") ? req->getParam("ch")->value().toInt() : 0;
        if (ch < 1 || ch > 512 || !req->hasParam("v")) { req->send(400, "text/plain", "Error"); return; }
        state.testVal[ch - 1] = constrain(req->getParam("v")->value().toInt(), 0, 255);
        state.testMask[ch - 1] = true;
        state.testUntil = timerUntil(120000);
        req->send(200, "text/plain", "OK");
    });

    server.on("/api/testClear", HTTP_GET, [](AsyncWebServerRequest *req){
        memset(state.testMask, 0, sizeof(state.testMask));
        state.testUntil = 0;
        req->send(200, "text/plain", "OK");
    });

    // --- Moving head positions ---
    server.on("/api/positions", HTTP_GET, [](AsyncWebServerRequest *req){
        StateLock lock;
        JsonDocument doc;
        JsonArray arr = doc.to<JsonArray>();
        for (size_t i = 0; i < state.positions.size(); i++) {
            JsonObject o = arr.add<JsonObject>();
            o["id"]    = i;
            o["name"]  = state.positions[i].name;
            o["heads"] = state.positions[i].heads.size();
            // Heads from before the lamp ids whose name belonged to several lamps: not guessed,
            // the page asks to save the position again
            JsonArray amb = o["ambiguous"].to<JsonArray>();
            for (auto &h : state.positions[i].heads) {
                if (!h.ambiguous) continue;
                bool dup = false;
                for (JsonVariant v : amb) dup |= h.fixture == v.as<const char*>();
                if (!dup) amb.add(h.fixture);
            }
        }
        String json;
        serializeJson(doc, json);
        req->send(200, "application/json", json);
    });

    // Save the current pan/tilt values of all moving heads as a position (same name = overwrite)
    server.on("/api/savePosition", HTTP_GET, [](AsyncWebServerRequest *req){
        String name = req->hasParam("name") ? req->getParam("name")->value() : "";
        name.trim();
        if (name.isEmpty() || name.length() > PRESET_NAME_MAX) {
            req->send(400, "text/plain", "Name fehlt oder ist zu lang");
            return;
        }
        StateLock lock;
        MhPosition pos;
        pos.name = name;
        for (auto &fx : state.fixtures) {
            const FixtureDefinition *def = getFixtureDef(fx.type);
            if (!def || def->offsetPan < 0) continue;
            int base = fx.start - 1;
            int p = base + def->offsetPan, t = base + def->offsetTilt;
            HeadPos hp = {fx.name,
                          (uint8_t)(p >= 0 && p < 512 ? state.dmx[p] : 128),
                          (uint8_t)(def->offsetTilt >= 0 && t < 512 ? state.dmx[t] : 128),
                          fx.id, false};
            pos.heads.push_back(hp);
        }
        if (pos.heads.empty()) {
            req->send(400, "text/plain", "Keine Moving Heads angelegt");
            return;
        }
        int idx = -1;
        for (size_t i = 0; i < state.positions.size(); i++) if (state.positions[i].name == name) idx = i;
        if (idx >= 0) state.positions[idx] = pos;
        else if (state.positions.size() < MAX_POSITIONS) state.positions.push_back(pos);
        else { req->send(409, "text/plain", "Maximal " + String(MAX_POSITIONS) + " Positionen"); return; }
        markStructureChanged();
        req->send(200, "text/plain", "OK");
    });

    // Recall position: move all stored heads there, BPM auto off for them
    server.on("/api/loadPosition", HTTP_GET, [](AsyncWebServerRequest *req){
        int id = req->hasParam("id") ? req->getParam("id")->value().toInt() : -1;
        StateLock lock;
        if (id < 0 || id >= (int)state.positions.size()) { req->send(400, "text/plain", "Error"); return; }
        if (listChanged(req, state.positions[id].name)) return;
        for (auto &h : state.positions[id].heads) {
            for (size_t i = 0; i < state.fixtures.size(); i++) {
                if (!h.id || state.fixtures[i].id != h.id) continue;
                state.fixtures[i].isAutoMoving = false;
                setFixtureMovement(i, h.pan, h.tilt);
            }
        }
        markConfigDirty();
        req->send(200, "text/plain", "OK");
    });

    server.on("/api/deletePosition", HTTP_GET, [](AsyncWebServerRequest *req){
        int id = req->hasParam("id") ? req->getParam("id")->value().toInt() : -1;
        StateLock lock;
        if (id < 0 || id >= (int)state.positions.size()) { req->send(400, "text/plain", "Error"); return; }
        if (listChanged(req, state.positions[id].name)) return;
        state.positions.erase(state.positions.begin() + id);
        markStructureChanged();
        req->send(200, "text/plain", "OK");
    });

    // API: moving head list
    server.on("/api/fixtures", HTTP_GET, [](AsyncWebServerRequest *req){
        StateLock lock;   // the list may be rebuilt by /api/saveConfig at the same time
        JsonDocument doc;
        JsonArray array = doc.to<JsonArray>();
        for (size_t i = 0; i < state.fixtures.size(); i++) {
            const FixtureDefinition* def = getFixtureDef(state.fixtures[i].type);
            if (def && def->offsetPan >= 0) {
                JsonObject obj = array.add<JsonObject>();
                obj["id"] = i;
                obj["name"] = state.fixtures[i].name;
                obj["start"] = state.fixtures[i].start;
                obj["isMH"] = true;
            }
        }
        String json;
        serializeJson(doc, json);
        req->send(200, "application/json", json);
    });

    // API: joystick movement
    server.on("/api/move", HTTP_GET, [](AsyncWebServerRequest *req){
        if (req->hasParam("id") && req->hasParam("p") && req->hasParam("t")) {
            int id = req->getParam("id")->value().toInt();
            uint8_t p = req->getParam("p")->value().toInt();
            uint8_t t = req->getParam("t")->value().toInt();
            StateLock lock;
            if(id >= 0 && id < (int)state.fixtures.size()) {
                if (state.fixtures[id].isAutoMoving) {
                    state.fixtures[id].isAutoMoving = false; // joystick takes over
                    markConfigDirty();
                }
                setFixtureMovement(id, p, t);
                req->send(200, "text/plain", "OK");
                return;
            }
        }
        req->send(400, "text/plain", "Error");
    });

    // API: save pan/tilt corner points A/B
    server.on("/api/save", HTTP_GET, [](AsyncWebServerRequest *req){
        if (req->hasParam("id") && req->hasParam("pt")) {
            int id = req->getParam("id")->value().toInt();
            String pt = req->getParam("pt")->value();
            StateLock lock;
            if(id >= 0 && id < (int)state.fixtures.size()) {
                auto &fx = state.fixtures[id];
                const FixtureDefinition* def = getFixtureDef(fx.type);
                int base = fx.start - 1;
                if(def && def->offsetPan >= 0 && def->offsetTilt >= 0 &&
                   base + max(def->offsetPan, def->offsetTilt) < 512) {
                    if(pt == "A") { 
                        fx.panMin = state.dmx[base+def->offsetPan]; 
                        fx.tiltMin = state.dmx[base+def->offsetTilt]; 
                    } else { 
                        fx.panMax = state.dmx[base+def->offsetPan]; 
                        fx.tiltMax = state.dmx[base+def->offsetTilt]; 
                    }
                    markStructureChanged();
                    req->send(200, "text/plain", "OK");
                    return;
                }
            }
        }
        req->send(400, "text/plain", "Error");
    });

    // API: moving head selected → return current state
    server.on("/api/select", HTTP_GET, [](AsyncWebServerRequest *req){
        int id = req->hasParam("id") ? req->getParam("id")->value().toInt() : -1;
        StateLock lock;
        if (id < 0 || id >= (int)state.fixtures.size()) {
            req->send(400, "text/plain", "Error");
            return;
        }
        auto &fx = state.fixtures[id];
        JsonDocument doc;
        doc["id"]   = id;
        doc["name"] = fx.name;
        doc["auto"] = fx.isAutoMoving;
        doc["pMin"] = fx.panMin;  doc["pMax"] = fx.panMax;
        doc["tMin"] = fx.tiltMin; doc["tMax"] = fx.tiltMax;

        // Extra channels: only those the fixture type has
        const FixtureDefinition *def = getFixtureDef(fx.type);
        JsonObject extras = doc["extras"].to<JsonObject>();
        for (int e = 0; e < EXTRA_COUNT; e++) {
            if (def && def->offsetExtra[e] >= 0) extras[EXTRA_NAMES[e]] = fx.extra[e];
        }
        String json;
        serializeJson(doc, json);
        req->send(200, "application/json", json);
    });

    // API: set auto mode explicitly (for the motor test)
    server.on("/api/setAuto", HTTP_GET, [](AsyncWebServerRequest *req){
        if (req->hasParam("id") && req->hasParam("on")) {
            int id = req->getParam("id")->value().toInt();
            StateLock lock;
            if (id >= 0 && id < (int)state.fixtures.size()) {
                state.fixtures[id].isAutoMoving = req->getParam("on")->value().toInt() != 0;
                markStructureChanged();
                req->send(200, "text/plain", state.fixtures[id].isAutoMoving ? "ON" : "OFF");
                return;
            }
        }
        req->send(400, "text/plain", "Error");
    });

    // API: toggle auto mode
    server.on("/api/toggleAuto", HTTP_GET, [](AsyncWebServerRequest *req){
        if (req->hasParam("id")) {
            int id = req->getParam("id")->value().toInt();
            StateLock lock;
            if(id >= 0 && id < (int)state.fixtures.size()) {
                state.fixtures[id].isAutoMoving = !state.fixtures[id].isAutoMoving;
                markStructureChanged();
                req->send(200, "text/plain", state.fixtures[id].isAutoMoving ? "ON" : "OFF");
                return;
            }
        }
        req->send(400, "text/plain", "Error");
    });

    // API: get config
    server.on("/api/getConfig", HTTP_GET, [](AsyncWebServerRequest *req){
        StateLock lock;
        JsonDocument doc;
        JsonArray arr = doc["fixtures"].to<JsonArray>();
        for (auto &fx : state.fixtures) {
            JsonObject o = arr.add<JsonObject>();
            o["id"] = fx.id;   // the lamp page sends it back: settings stay with the lamp when renamed
            o["name"] = fx.name; o["start"] = fx.start; o["type"] = fx.type;
            o["group"] = fx.group;
        }
        JsonObject types = doc["fixtureTypes"].to<JsonObject>();
        for (auto &kv : state.fixtureTypes) {
            fixtureDefToJson(types[kv.first].to<JsonObject>(), kv.second);
        }
        doc["rev"]    = state.rev;      // browsers compare with the live status → reload
        doc["fixRev"] = state.fixRev;   // sent back by the lamp page when saving
        doc["master"] = state.master;
        doc["effect"] = state.currentEffect;
        doc["audioThreshold"] = state.audioThreshold;
        doc["dropEnabled"] = state.dropEnabled;
        doc["timerSpeed"] = state.timerSpeed;
        char hex[8];
        snprintf(hex, sizeof(hex), "#%02x%02x%02x", state.colorR, state.colorG, state.colorB);
        doc["color"] = hex;
        doc["dropAction"]   = state.dropAction;
        doc["dropPreset"]   = state.dropPreset;
        doc["beatSync"]     = state.beatSync;
        doc["stepsPerBeat"] = state.stepsPerBeat;
        doc["movePattern"]  = state.movePattern;
        doc["moveSpread"]   = state.moveSpread;
        doc["autoShow"]     = state.autoShow;
        doc["showBeats"]    = state.showBeats;
        doc["netInput"]     = state.netInput;
        doc["netUniverse"]  = state.netUniverse;
        groupsToJsonPublic(doc["groups"].to<JsonArray>());
        paletteToJsonPublic(doc["palette"].to<JsonObject>());
        JsonObject fog = doc["fog"].to<JsonObject>();
        fog["channel"]     = state.fogChannel;
        fog["level"]       = state.fogLevel;
        fog["onDrop"]      = state.fogOnDrop;
        fog["dropSec"]     = state.fogDropSec;
        fog["intervalMin"] = state.fogIntervalMin;
        fog["intervalSec"] = state.fogIntervalSec;
        doc["standbyMin"]    = state.standbyMin;
        doc["standbyPreset"] = state.standbyPreset;
        doc["cueLoop"]       = state.cueLoop;
        doc["calibrated"]    = state.calibrated;
        doc["fadeMs"]        = state.fadeMs;
        doc["fxWidth"]       = state.fxWidth;
        doc["fxIntensity"]   = state.fxIntensity;
        doc["levelDim"]      = state.levelDim;
        doc["levelDimDepth"] = state.levelDimDepth;
        JsonObject sched = doc["schedule"].to<JsonObject>();
        sched["on"]     = state.scheduleOn;
        sched["start"]  = state.scheduleStart;
        sched["end"]    = state.scheduleEnd;
        sched["preset"] = state.schedulePreset;
        sched["time"]   = currentTimeString();   // empty = no time yet
        doc["displayOffMin"] = state.displayOffMin;
        doc["autoShowSmart"] = state.autoShowSmart;
        JsonObject sync = doc["syncCfg"].to<JsonObject>();
        sync["role"]  = state.syncRole;
        sync["group"] = state.syncGroup;
        JsonObject mq = doc["mqttCfg"].to<JsonObject>();
        mq["on"]      = state.mqttOn;
        mq["host"]    = state.mqttHost;
        mq["port"]    = state.mqttPort;
        mq["user"]    = state.mqttUser;
        mq["hasPass"] = state.mqttPass.length() > 0;   // never send the password itself
        mq["topic"]   = state.mqttTopic;
        JsonObject au = doc["authCfg"].to<JsonObject>();
        au["on"]      = state.authOn;
        au["user"]    = state.authUser;
        au["hasPass"] = state.authPass.length() >= 4;   // never send the password itself
        au["ownOtaPass"] = state.otaPass.length() >= 4; // false = factory default
        au["ownApPass"]  = state.apPass.length() >= 8;
        JsonArray chases = doc["userChases"].to<JsonArray>();
        for (int c = 0; c < USER_CHASES; c++) chases.add(state.userChases[c].name);
        doc["ip"]           = WiFi.isConnected() ? WiFi.localIP().toString() : WiFi.softAPIP().toString();
        if (WiFi.isConnected()) {            // which access point, how good (System page)
            JsonObject w = doc["wifiLink"].to<JsonObject>();
            w["ssid"]    = WiFi.SSID();
            w["bssid"]   = WiFi.BSSIDstr();
            w["channel"] = WiFi.channel();
            w["rssi"]    = WiFi.RSSI();
        }
        String json;
        serializeJson(doc, json);
        req->send(200, "application/json", json);
    });

    // API: save config
    // The body may arrive in several chunks → collect first, then parse
    server.on("/api/saveConfig", HTTP_POST, [](AsyncWebServerRequest *req){}, NULL,
    [](AsyncWebServerRequest *req, uint8_t *data, size_t len, size_t index, size_t total){
        const char *body = collectBody(req, data, len, index, total);
        if (!body) return;

        JsonDocument doc;
        if (deserializeJson(doc, body, total)) {
            req->send(400, "text/plain", "JSON Error");
            return;
        }

        // Check everything before touching the state: a missing list would empty the
        // lamps, a channel offset outside the type would write into foreign lamps
        String bad = checkFixtureConfig(doc);
        if (bad.length()) {
            req->send(400, "text/plain", bad);
            return;
        }

        StateLock lock;
        // Another browser saved the lamp list since this page loaded it → don't overwrite
        if (doc["rev"].is<uint32_t>() && doc["rev"].as<uint32_t>() != state.fixRev) {
            req->send(409, "text/plain", "Die Lampenliste wurde inzwischen woanders geändert");
            return;
        }

        // MH limits, auto mode and extra channels stay with the lamp: matched by its id
        // (pages without ids: by name, only if unique – see fixture_ids.h)
        std::vector<Fixture> oldFixtures = state.fixtures;
        std::vector<FixtureKey> oldKeys, newKeys;
        for (auto &fx : oldFixtures) oldKeys.push_back({fx.id, fx.name.c_str()});
        for (JsonObject o : doc["fixtures"].as<JsonArray>())
            newKeys.push_back({(uint16_t)(o["id"] | 0), (o["name"] | "")});
        uint16_t nextId = state.nextFixtureId;
        std::vector<int> match = matchFixtures(oldKeys, newKeys, nextId);
        state.nextFixtureId = nextId;

        state.fixtures.clear();
        size_t n = 0;
        for (JsonObject o : doc["fixtures"].as<JsonArray>()) {
            Fixture fx;
            fx.id = newKeys[n].id;
            fx.name = o["name"].as<String>();
            fx.start = constrain(o["start"].as<int>(), 1, 512);
            fx.type = o["type"].as<String>();
            fx.group = constrain((int)(o["group"] | 0), 0, GROUP_COUNT);
            if (match[n] >= 0) {
                const Fixture &old = oldFixtures[match[n]];
                fx.panMin = old.panMin;   fx.panMax = old.panMax;
                fx.tiltMin = old.tiltMin; fx.tiltMax = old.tiltMax;
                fx.isAutoMoving = old.isAutoMoving;
                memcpy(fx.extra, old.extra, sizeof(fx.extra));
            }
            state.fixtures.push_back(fx);
            n++;
        }
        // Positions: heads of deleted lamps go; the name follows a renamed lamp
        for (auto &pos : state.positions) {
            std::vector<HeadPos> kept;
            for (auto &h : pos.heads) {
                if (h.ambiguous) { kept.push_back(h); continue; }
                for (auto &fx : state.fixtures)
                    if (fx.id == h.id) { HeadPos k = h; k.fixture = fx.name; kept.push_back(k); break; }
            }
            pos.heads = kept;
        }
        state.fixtureTypes.clear();
        for (JsonPair kv : doc["fixtureTypes"].as<JsonObject>()) {
            state.fixtureTypes[kv.key().c_str()] = fixtureDefFromJson(kv.value().as<JsonObject>());
        }
        memset(state.dmx, 0, sizeof(state.dmx)); // Clear old values at shifted addresses
        updateDMXChannelCount();                 // also re-applies gobo & co.

        // Flash writing and DMX restart are done by the effect task
        state.dmxReinit = true;
        state.fixRev = state.fixRev + 1;
        state.rev = state.rev + 1;
        configSaveNow = true;
        req->send(200, "text/plain", "OK");
    });
}
