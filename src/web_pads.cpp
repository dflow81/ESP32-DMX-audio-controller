// Pads (page "Tasten"): read/save the assignment, press pads
#include "web.h"
#include "web_util.h"
#include "state.h"
#include "pads.h"
#include <ArduinoJson.h>

void registerPadRoutes() {
    // API: assignment + state for the pad page
    server.on("/api/pads", HTTP_GET, [](AsyncWebServerRequest *req){
        JsonDocument doc;
        {
            StateLock lock;
            padsToJson(doc["pads"].to<JsonArray>());
            doc["rev"] = state.padRev;
        }
        String json;
        serializeJson(doc, json);
        req->send(200, "application/json", json);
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
