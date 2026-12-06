#pragma once

// Credentials for OTA updates (web page /update and PlatformIO upload via Wi-Fi).
// OTA_DEFAULT_PASSWORD is only the factory default: change it on the Wi-Fi page
// ("Update-Passwort"); for PlatformIO uploads put the new password in
// platformio_local.ini (see platformio.ini).
#define OTA_HOSTNAME "dmx-controller"   // reachable as http://dmx-controller.local
#define OTA_USER     "admin"
#define OTA_DEFAULT_PASSWORD "dmxupdate"

// Apply a changed update password to ArduinoOTA (done in handleOTA())
void otaPasswordChanged();

// Starts ArduinoOTA and registers the update page /update on the web server
void setupOTA();

// Must be called regularly (in loop())
void handleOTA();

// Before writing an update (firmware or file system, fs=true): stops auto-save,
// unmounts the file system for fs. Shared by all update paths.
void otaBeginUpdate(bool fs);
