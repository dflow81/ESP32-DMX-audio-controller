#pragma once
#include <ESPAsyncWebServer.h>
#include <ArduinoJson.h>
#include "state.h"

// Shared helpers for the web routes (defined in web.cpp)

// Max. size of a request body (config, cue list, chase, backup)
#define MAX_CONFIG_BODY 16384
#define MAX_RESTORE_BODY 32768   // backups (older ones are pretty-printed and larger)

// Have the config saved immediately (instead of after 5 s), done by the effect task
extern volatile bool configSaveNow;

// Collects a request body that may arrive in several chunks.
// Returns the complete body once the last chunk is there, otherwise nullptr.
const char* collectBody(AsyncWebServerRequest *req, uint8_t *data, size_t len, size_t index, size_t total,
                        size_t maxLen = MAX_CONFIG_BODY);

void presetToJson(JsonArray arr, int id, const Preset &p);

// Protection against foreign web pages (CSRF): every /api/ request and the update upload
// must carry this header. The pages add it automatically (i18n.js); a foreign page
// cannot set it without the controller's permission (CORS preflight).
#define API_HEADER "X-DMX"
bool apiHeaderOk(AsyncWebServerRequest *req);

// Request addressed to the controller by IP or by its own name, and (if the browser sent an
// Origin) coming from one of its own pages? Protection against DNS rebinding. Checked by the
// first middleware; body/upload handlers run before it and must call this themselves.
bool addressOk(AsyncWebServerRequest *req);

// Login of the password protection OK (or protection off)?
// Needed in body/upload handlers: the library calls them BEFORE the middleware.
bool loginOk(AsyncWebServerRequest *req);

// Login for update/backup OK (web password if protection is on, otherwise update password)?
bool adminLoginOk(AsyncWebServerRequest *req);

// Access to update/backup: with password protection its login suffices (checked by the middleware),
// without password protection the update login from ota.h applies. Requests authentication if needed.
bool adminAuthorized(AsyncWebServerRequest *req);

// Routes by topic
void registerShowRoutes();      // web_show.cpp
void registerFixtureRoutes();   // web_fixtures.cpp
void registerSystemRoutes();    // web_system.cpp
void registerPadRoutes();       // web_pads.cpp

// Index-based actions (load/delete preset or position): the browser also sends the name
// it showed. If another browser changed the list meanwhile, the index may point to a
// different entry → 409 instead of acting on the wrong one. Without "name": accepted.
inline bool listChanged(AsyncWebServerRequest *req, const String &actual) {
    if (!req->hasParam("name") || req->getParam("name")->value() == actual) return false;
    req->send(409, "text/plain", "Die Liste wurde inzwischen geändert – bitte neu versuchen");
    return true;
}

