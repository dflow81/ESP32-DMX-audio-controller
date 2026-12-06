#pragma once

// Hotspot if no Wi-Fi is configured or reachable.
// AP_DEFAULT_PASSWORD is only the factory default – change it on the Wi-Fi page
// ("Hotspot-Passwort", 8–63 characters).
#define AP_SSID     "DMX-Controller"
#define AP_DEFAULT_PASSWORD "12345678"

// Connects to the saved Wi-Fi, otherwise hotspot
void setupWiFi();

// Keeps the connection alive (call in loop()):
// retries regularly and turns the hotspot on/off as needed
void handleWiFi();
