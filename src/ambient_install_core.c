/**
 * @file ambient_install_core.c
 * @ingroup ambient_install_core
 * @brief Home > Sounds' loops installed from the card: sounds.bin checked, written into the "sounds" partition,
 *        checked again, then read into PSRAM.
 */
#include "ambient_install_core.h"
#include <stdio.h>
#include <string.h>
#include "ambient_core.h"
#include "esp_heap_caps.h"
#include "esp_partition.h"
#include "esp_rom_crc.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#define CHUNK (64 * 1024)                       /**< read and written at a time, bytes */

static volatile int s_state;                    /**< 0 none, 1 running, 2 done, 3 failed */
static volatile uint32_t s_done;                /**< bytes written */
static uint32_t s_total;                        /**< bytes to write */

/**
 * @brief Reads sounds.bin's header and checks it fits: version 2 (size and CRC), as big as it says, not bigger
 *        than the partition.
 * @param[in] f  the file, at its start (left after the header)
 * @param[in] p  the partition
 * @param[out] h  gets the header's bytes
 * @param[out] info  gets what it says
 * @return true if it can be installed
 */
static bool file_ok(FILE *f, const esp_partition_t *p, uint8_t *h, ambient_pack_t *info)
{
    if (!f || !p || fread(h, 1, AMBIENT_PACK_HEADER, f) != AMBIENT_PACK_HEADER || !ambient_pack_header(h, info)
            || info->version < 2 || info->size > p->size) {
        return false;
    }
    const long here = ftell(f);
    const bool whole = fseek(f, 0, SEEK_END) == 0 && ftell(f) == (long)info->size;
    fseek(f, here, SEEK_SET);
    return whole;
}

/* (documented in ambient_install_core.h) */
bool is_ambient_installable(void)
{
    if (is_ambient_flashed() || s_state == 1) {
        return false;
    }
    FILE *f = fopen(AMBIENT_PACK_FILE, "rb");
    uint8_t h[AMBIENT_PACK_HEADER];
    ambient_pack_t info;
    const bool ok = file_ok(f, ambient_partition(), h, &info);
    if (f) {
        fclose(f);
    }
    return ok;
}

/**
 * @brief The install (a task on core 0): the body written and its CRC checked against the header's, read back
 *        from the flash and checked again, the header last; then the sounds read into PSRAM.
 * @param[in] arg  unused
 */
static void install_task(void *arg)
{
    const esp_partition_t *p = ambient_partition();
    FILE *f = fopen(AMBIENT_PACK_FILE, "rb");
    uint8_t h[AMBIENT_PACK_HEADER];
    ambient_pack_t info = {0};
    uint8_t *buf = heap_caps_malloc(CHUNK, MALLOC_CAP_SPIRAM);
    bool ok = buf && file_ok(f, p, h, &info);
    if (ok) {
        s_total = info.size;
        printf("ambient: installing %s (%u KB) into the sounds partition\n", AMBIENT_PACK_FILE,
               (unsigned)(info.size / 1024));
        /* all at once, header and all: until the header is written again, the flash has no sounds */
        ok = esp_partition_erase_range(p, 0, (info.size + 0xFFF) & ~0xFFFu) == ESP_OK;
    }
    uint32_t crc = 0;
    for (uint32_t at = info.header; ok && at < info.size;) {
        const size_t want = info.size - at < CHUNK ? info.size - at : CHUNK, n = fread(buf, 1, want, f);
        ok = n == want && esp_partition_write(p, at, buf, n) == ESP_OK;
        crc = esp_rom_crc32_le(crc, buf, n);
        at += n;
        s_done = at;
    }
    ok = ok && crc == info.crc;                         /* the file is as it was made */
    if (ok) {                                           /* and the flash holds it as read */
        crc = 0;
        for (uint32_t at = info.header; ok && at < info.size; at += CHUNK) {
            const size_t n = info.size - at < CHUNK ? info.size - at : CHUNK;
            ok = esp_partition_read(p, at, buf, n) == ESP_OK;
            crc = esp_rom_crc32_le(crc, buf, n);
        }
        ok = ok && crc == info.crc && esp_partition_write(p, 0, h, AMBIENT_PACK_HEADER) == ESP_OK;
    }
    if (f) {
        fclose(f);
    }
    heap_caps_free(buf);
    if (ok) {
        ambient_load();                                 /* (the screen is still dark: plain reads past 16 MiB) */
        ok = is_ambient_flashed();
    }
    printf("ambient: install %s\n", ok ? "done" : "failed (sounds.bin damaged, or not this firmware's?)");
    s_state = ok ? 2 : 3;
    vTaskDelete(NULL);
}

/* (documented in ambient_install_core.h) */
bool ambient_install(void)
{
    if (!is_ambient_installable()) {
        return false;
    }
    s_state = 1;
    s_done = 0;
    s_total = 0;
    if (xTaskCreatePinnedToCore(install_task, "sounds", 4096, NULL, 1, NULL, 0) != pdPASS) {
        s_state = 0;
        return false;
    }
    return true;
}

/* (documented in ambient_install_core.h) */
int ambient_install_poll(uint32_t *done, uint32_t *total)
{
    if (done) {
        *done = s_done;
    }
    if (total) {
        *total = s_total;
    }
    const int st = s_state;
    if (st == 2 || st == 3) {
        s_state = 0;
    }
    return st;
}
