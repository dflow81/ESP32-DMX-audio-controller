#pragma once

// Update directly from the GitHub releases (button on the update page).
//
// Looking for a new release is done by the browser itself (api.github.com allows that).
// Installing: the controller notes the job, restarts and downloads *-firmware.bin and
// *-littlefs.bin right after the start ("update mode": no audio, effects, MQTT …), because
// an HTTPS connection needs a lot of contiguous RAM that is fragmented in normal operation.
//
//   GET  /api/version         versions, repo, state of the installation (no admin login)
//   POST /api/update/install  restart into update mode, then install the newest release
//                             (admin login, like /update)

#define GITHUB_REPO "dflow81/ESP32-DMX-audio-controller"

// Version of this firmware (from the git tag, see gen_version.py)
const char *firmwareVersion();

// Registers the routes above (called from setupOTA())
void setupGithubUpdate();

// In setup(), before the normal tasks start: was an installation requested before the
// restart? Clears the request (so a crash can't cause a restart loop).
bool githubUpdatePending();

// Starts the download in update mode (after setupWiFi() and setupWeb())
void runGithubUpdateMode();

// True while the controller is in update mode
bool githubUpdateMode();
