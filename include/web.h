#pragma once
#include <ESPAsyncWebServer.h>

// Global web server objects (defined in web.cpp)
extern AsyncWebServer server;
extern AsyncWebSocket ws;

// Setup functions
void setupWiFi();
void setupWeb();

// Live status as JSON (for /api/status and the WebSocket)
String buildStatusJson(bool beat);

// Sends the live status via WebSocket to all browsers (call in loop()):
// immediately on beat/drop, otherwise every 100 ms
void handleLiveStatus();

// File sending state for /api/load: running sends, queued requests, 503s since boot
struct WebFileStats { int sends; int queued; uint32_t busyHeap; uint32_t busyQueue; };
WebFileStats webFileStats();
