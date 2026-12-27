// Pads (page "Tasten"): read/save the assignment, press pads
#include "web.h"
#include "web_util.h"
#include "state.h"
#include "pads.h"
#include <ArduinoJson.h>
#include "netinput.h"

void registerPadRoutes() {
    // API: assignment + state for the pad page
    server.on("/api/pads", HTTP_GET, [](AsyncWebServerRequest *req){
        JsonDocument doc;
        {
            StateLock lock;
            padsToJson(doc["pads"].to<JsonArray>());
            doc["rev"] = state.padRev;
            JsonArray lit = doc["lit"].to<JsonArray>();
            for (int i = 0; i < PAD_COUNT; i++) lit.add(padLit(i));
            doc["room"] = state.lastRoomSent;
            doc["locked"] = padLightLocked();
            doc["held"] = padHeld() + 1;
            doc["master"] = state.master;       // master bar at the bottom of the page
            doc["blackout"] = (bool)state.blackout;
        }
        doc["mqtt"] = (bool)state.mqttConnected;
        doc["dropEnabled"] = (bool)state.dropEnabled;
        String json;
        serializeJson(doc, json);
        req->send(200, "application/json", json);
    });

    // API: "Ausrasten" – end what the active pads switched (Live page)
    server.on("/api/padRelease", HTTP_GET, [](AsyncWebServerRequest *req){
        {
            StateLock lock;
            padReleaseAll();
        }
        req->send(200, "text/plain", "OK");
    });

    // API: press a pad. n=1…16, a=press (latched pads)
    server.on("/api/pad", HTTP_GET, [](AsyncWebServerRequest *req){
        int n = req->hasParam("n") ? req->getParam("n")->value().toInt() - 1 : -1;
        String a = req->hasParam("a") ? req->getParam("a")->value() : "";
        bool hold = a == "down" || a == "keep" || a == "up";
        if (n < 0 || n >= PAD_COUNT || (a != "press" && !hold)) {
            req->send(400, "text/plain", "Ungültige Taste");
            return;
        }
        PadResult r;
        String param;
        PadAction act;
        int room;
        {
            StateLock lock;
            r = hold ? padHold(n, a == "down" ? PAD_DOWN : a == "keep" ? PAD_KEEP : PAD_UP) : padPress(n);
            param = state.pads[n].param;
            act = state.pads[n].act;
            room = state.pads[n].room;
        }
        switch (r) {
        case PAD_OK:      req->send(200, "text/plain", "OK"); break;
        case PAD_BAD:
            req->send(400, "text/plain", hold ? "Diese Taste ist frei oder keine Halte-Taste"
                                              : "Diese Taste ist frei oder eine Halte-Taste");
            break;
        case PAD_MISSING:
            req->send(404, "text/plain", act == PAD_CUE ? String("Die Cue-Liste ist leer")
                                                        : "Preset „" + param + "“ fehlt");
            break;
        case PAD_LOCKED:
            req->send(409, "text/plain", room >= 0
                ? "Licht wird gerade von außen gesteuert (Sync/PC) – nur das Raumlicht wurde geschaltet"
                : "Licht wird gerade von außen gesteuert (Sync/PC) – Taste nicht ausgeführt");
            break;
        }
    });

    // API: save the assignment {"pads":[…16], "rev":N}
    server.on("/api/savePads", HTTP_POST, [](AsyncWebServerRequest *req){}, NULL,
    [](AsyncWebServerRequest *req, uint8_t *data, size_t len, size_t index, size_t total){
        const char *body = collectBody(req, data, len, index, total);
        if (!body) return;
        JsonDocument doc;
        if (deserializeJson(doc, body, total) || !doc["pads"].is<JsonArray>()) {
            req->send(400, "text/plain", "JSON Error");
            return;
        }
        StateLock lock;
        // Another device saved since this page loaded the assignment → don't overwrite
        if (!doc["rev"].is<uint32_t>() || doc["rev"].as<uint32_t>() != state.padRev) {
            req->send(409, "text/plain", "Die Tasten wurden inzwischen geändert – bitte neu laden");
            return;
        }
        padsFromJson(doc["pads"].as<JsonArrayConst>());
        state.padRev = state.padRev + 1;
        markStructureChanged();
        req->send(200, "text/plain", "OK");
    });
}
