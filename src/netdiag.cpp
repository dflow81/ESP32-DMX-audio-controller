// Diagnostic build only (-DNET_DEBUG): watches whether the lwIP thread still works
// through its mailbox and, when it does not, logs every task's state.
#ifdef NET_DEBUG
#include <Arduino.h>
#include <lwip/tcpip.h>
#include <freertos/task.h>
#include <WiFi.h>
#include <esp_wifi.h>

static volatile uint32_t tcpipSeen = 0;

static void tcpipPing(void *) { tcpipSeen = millis(); }

static const char *stateName(eTaskState s) {
    switch (s) {
        case eRunning: return "RUN";
        case eReady: return "READY";
        case eBlocked: return "BLOCK";
        case eSuspended: return "SUSP";
        case eDeleted: return "DEL";
        default: return "?";
    }
}

static void dumpTasks() {
    static const char *names[] = {"tiT", "async_tcp", "wifi", "sys_evt", "arduino_events", "mqttTask",
                                  "AudioTask", "effectTask", "dmxTask", "loopTask", "displayTask",
                                  "IDLE0", "IDLE1"};
    for (const char *n : names) {
        TaskHandle_t h = xTaskGetHandle(n);
        if (!h) { Serial.printf("  task %-15s fehlt\n", n); continue; }
        BaseType_t c = xTaskGetAffinity(h);
        Serial.printf("  task %-15s %-5s prio %2u core %d stack %u\n", n, stateName(eTaskGetState(h)),
                      (unsigned)uxTaskPriorityGet(h), c == tskNO_AFFINITY ? -1 : (int)c,
                      (unsigned)uxTaskGetStackHighWaterMark(h));
    }
}

static void netDiagTask(void *) {
    uint32_t lastDump = 0;
    tcpipSeen = millis();
    for (;;) {
        err_t e = tcpip_callback_with_block(tcpipPing, nullptr, 0);
        uint32_t now = millis();
        uint32_t age = now - tcpipSeen;
        if ((age > 3000 || e != ERR_OK) && now - lastDump > 5000) {
            lastDump = now;
            Serial.printf("NETDIAG: lwIP-Thread seit %u ms still, callback %d, heap %u (min %u, Block %u)\n",
                          age, (int)e, ESP.getFreeHeap(), ESP.getMinFreeHeap(), ESP.getMaxAllocHeap());
            dumpTasks();
        }
        static uint32_t lastInfo = 0;
        if (now - lastInfo >= (now < 30000 ? 1000u : 5000u)) {
            lastInfo = now;
            wifi_ap_record_t ap;
            int rssi = esp_wifi_sta_get_ap_info(&ap) == ESP_OK ? ap.rssi : 0;
            Serial.printf("NETINFO rssi %d status %d heap %u min %u intern %u\n", rssi, (int)WiFi.status(),
                          ESP.getFreeHeap(), ESP.getMinFreeHeap(),
                          (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT));
            static const char *watch[] = {"async_tcp", "loopTask", "mqttTask", "AudioTask", "effectTask", "tiT"};
            Serial.print("NETSTACK");
            for (const char *n : watch) {
                TaskHandle_t h = xTaskGetHandle(n);
                if (h) Serial.printf(" %s %u", n, (unsigned)uxTaskGetStackHighWaterMark(h));
            }
            Serial.println();
        }
        vTaskDelay(pdMS_TO_TICKS(1000));
    }
}

void startNetDiag() {
    WiFi.onEvent([](arduino_event_id_t ev, arduino_event_info_t info) {
        const uint8_t *m = info.wifi_ap_staconnected.mac;
        Serial.printf("HOTSPOT: Gerät %02x:%02x:%02x:%02x:%02x:%02x verbunden\n", m[0], m[1], m[2], m[3], m[4], m[5]);
    }, ARDUINO_EVENT_WIFI_AP_STACONNECTED);
    WiFi.onEvent([](arduino_event_id_t ev, arduino_event_info_t info) {
        const uint8_t *m = info.wifi_ap_stadisconnected.mac;
        Serial.printf("HOTSPOT: Gerät %02x:%02x:%02x:%02x:%02x:%02x getrennt\n", m[0], m[1], m[2], m[3], m[4], m[5]);
    }, ARDUINO_EVENT_WIFI_AP_STADISCONNECTED);
    WiFi.onEvent([](arduino_event_id_t ev, arduino_event_info_t info) {
        Serial.printf("HOTSPOT: IP %s vergeben\n", IPAddress(info.wifi_ap_staipassigned.ip.addr).toString().c_str());
    }, ARDUINO_EVENT_WIFI_AP_STAIPASSIGNED);
    xTaskCreatePinnedToCore(netDiagTask, "netDiag", 4096, nullptr, 6, nullptr, 1);
}
#endif
