// Switches an ESP32 from the old partition table (default.csv) to partitions.csv
// without USB. Runs at startup, before anything else touches the flash:
//
//  1. Table on the flash == wanted table → nothing to do (normal case).
//  2. Safety checks: nvs, otadata and the first app slot must stay at the same
//     place, the running firmware must fit. Otherwise: leave everything as it is.
//  3. If the firmware is running from the second app slot (which lies somewhere
//     else in the new table), copy it to the first slot and restart from there.
//  4. Write the new table (one 4 KB flash sector, a few milliseconds), check it,
//     restart. The file system is at a new place: it gets formatted at the next
//     start and has to be uploaded again (the update page is part of the firmware).
//
// If power fails exactly while step 4 writes, the ESP32 no longer starts → USB.
#include <memory>
#include <new>
#include <Arduino.h>
#include <esp_flash.h>
#include <esp_ota_ops.h>
#include <esp_partition.h>
#include "partition_migrate.h"
#include "partition_table_wanted.h"   // generated from partitions.csv (gen_parttable.py)

static const uint32_t PT_OFFSET = 0x8000;
static const uint32_t PT_SECTOR = 0x1000;
static const size_t   PT_LEN    = sizeof(PARTITION_TABLE_WANTED);   // 0xC00

struct __attribute__((packed)) PtEntry {
    uint16_t magic;      // 0x50AA
    uint8_t  type, subtype;
    uint32_t offset, size;
    char     label[16];
    uint32_t flags;
};

static bool findEntry(const uint8_t *tbl, uint8_t type, uint8_t subtype, PtEntry &out) {
    for (size_t i = 0; i + sizeof(PtEntry) <= PT_LEN; i += sizeof(PtEntry)) {
        PtEntry e;
        memcpy(&e, tbl + i, sizeof(e));
        if (e.magic != 0x50AA) break;
        if (e.type == type && e.subtype == subtype) { out = e; return true; }
    }
    return false;
}

static bool samePlace(const uint8_t *a, const uint8_t *b, uint8_t type, uint8_t subtype, bool sameSize) {
    PtEntry x, y;
    if (!findEntry(a, type, subtype, x) || !findEntry(b, type, subtype, y)) return false;
    return x.offset == y.offset && (!sameSize || x.size == y.size);
}

// Step 3: copy the running firmware into the first app slot and boot from there
static void moveToFirstSlot(const esp_partition_t *running) {
    const esp_partition_t *target = esp_partition_find_first(ESP_PARTITION_TYPE_APP, ESP_PARTITION_SUBTYPE_APP_OTA_0, nullptr);
    if (!target || target == running || target->size < running->size) {
        Serial.println("Partitionen: erster App-Bereich nicht nutzbar – Umstellung abgebrochen");
        return;
    }
    Serial.printf("Partitionen: kopiere Firmware von 0x%06x nach 0x%06x …\n",
                  (unsigned)running->address, (unsigned)target->address);
    esp_ota_handle_t h;
    if (esp_ota_begin(target, OTA_SIZE_UNKNOWN, &h) != ESP_OK) return;
    // Buffers only on the heap while needed: static ones would cost internal RAM for
    // good, which the Wi-Fi driver lacks under load
    const size_t BUF = 4096;
    std::unique_ptr<uint8_t[]> buf(new (std::nothrow) uint8_t[BUF]);
    if (!buf) { esp_ota_abort(h); return; }
    for (uint32_t pos = 0; pos < running->size; pos += BUF) {
        if (esp_partition_read(running, pos, buf.get(), BUF) != ESP_OK ||
            esp_ota_write(h, buf.get(), BUF) != ESP_OK) {
            esp_ota_abort(h);
            Serial.println("Partitionen: Kopieren fehlgeschlagen – Umstellung abgebrochen");
            return;
        }
    }
    if (esp_ota_end(h) != ESP_OK || esp_ota_set_boot_partition(target) != ESP_OK) {
        Serial.println("Partitionen: Kopie ungültig – Umstellung abgebrochen");
        return;
    }
    Serial.println("Partitionen: Neustart aus dem ersten App-Bereich");
    delay(200);
    esp_restart();
}

void migratePartitionTable() {
    std::unique_ptr<uint8_t[]> currentBuf(new (std::nothrow) uint8_t[PT_LEN]);
    if (!currentBuf) return;
    uint8_t *current = currentBuf.get();
    if (esp_flash_read(nullptr, current, PT_OFFSET, PT_LEN) != ESP_OK) return;
    if (memcmp(current, PARTITION_TABLE_WANTED, PT_LEN) == 0) return;   // already right

    const uint8_t *wanted = PARTITION_TABLE_WANTED;
    PtEntry wantApp;
    const esp_partition_t *running = esp_ota_get_running_partition();
    bool ok = running &&
              samePlace(current, wanted, ESP_PARTITION_TYPE_DATA, ESP_PARTITION_SUBTYPE_DATA_NVS, true) &&
              samePlace(current, wanted, ESP_PARTITION_TYPE_DATA, ESP_PARTITION_SUBTYPE_DATA_OTA, true) &&
              samePlace(current, wanted, ESP_PARTITION_TYPE_APP, ESP_PARTITION_SUBTYPE_APP_OTA_0, false) &&
              findEntry(wanted, ESP_PARTITION_TYPE_APP, ESP_PARTITION_SUBTYPE_APP_OTA_0, wantApp) &&
              wantApp.size >= running->size;
    if (!ok) {
        Serial.println("Partitionen: Tabelle weicht ab, automatische Umstellung nicht möglich – bitte per USB flashen");
        return;
    }

    if (running->address != wantApp.offset) {
        moveToFirstSlot(running);   // restarts on success
        return;
    }

    // Step 4: write the new table. The normal flash functions refuse this region,
    // so use a copy of the flash driver without that check (same locking + cache handling).
    esp_flash_t chip = *esp_flash_default_chip;
    esp_flash_os_functions_t os = *chip.os_func;
    os.region_protected = nullptr;
    chip.os_func = &os;

    std::unique_ptr<uint8_t[]> sectorBuf(new (std::nothrow) uint8_t[PT_SECTOR]);
    if (!sectorBuf) return;
    uint8_t *sector = sectorBuf.get();
    for (int attempt = 0; attempt < 3; attempt++) {
        memset(sector, 0xFF, PT_SECTOR);
        memcpy(sector, wanted, PT_LEN);
        Serial.printf("Partitionen: schreibe neue Tabelle (Versuch %d)\n", attempt + 1);
        if (esp_flash_erase_region(&chip, PT_OFFSET, PT_SECTOR) == ESP_OK &&
            esp_flash_write(&chip, sector, PT_OFFSET, PT_SECTOR) == ESP_OK &&
            esp_flash_read(nullptr, sector, PT_OFFSET, PT_LEN) == ESP_OK &&
            memcmp(sector, wanted, PT_LEN) == 0) {
            Serial.println("Partitionen: neue Tabelle geschrieben, Neustart");
            delay(200);
            esp_restart();
        }
    }
    // Could not write the new one: put the old table back so the ESP32 still starts
    Serial.println("Partitionen: Schreiben fehlgeschlagen, alte Tabelle wird zurückgeschrieben");
    memset(sector, 0xFF, PT_SECTOR);
    memcpy(sector, current, PT_LEN);
    esp_flash_erase_region(&chip, PT_OFFSET, PT_SECTOR);
    esp_flash_write(&chip, sector, PT_OFFSET, PT_SECTOR);
}
