/**
 * @file avatar_store.c
 * @brief The avatars' pixels, read from the flash, and installing them from the card.
 *
 *  Two sets (partitions.csv):
 *  - the set's emoji in the "avatars" partition (7 MB) that both app slots share, so each slot only holds the code
 *    and a firmware update from the card fits. It's mapped: it's within the flash's first 16 MiB (the core's
 *    bootloader maps the flash with 24-bit addresses).
 *  - their skin-tone versions in "avatars_hi" (8 MB), past the first 16 MiB: that can't be mapped, but plain reads
 *    and writes reach it (32-bit addresses: tested on the 4B's 32 MB flash), so at start-up a background task reads
 *    it into PSRAM (6 MB, about a second); until then the toned avatars are blank.
 *
 * Each partition holds its file (tools/gen_avatars.py's extras/avatars.bin, tools/gen_avatar_tones.py's
 * extras/avatar_tones.bin): a 16-byte header (magic "AVTR" or "AVTT", version, count, size, CRC-32 of the pixels),
 * then the pixels. A set is used when its header matches this firmware's (count, size, CRC). Otherwise it's blank,
 * and if the card has the file in its root, avatars_install() writes it into the partition (header last, so a cut-off
 * install isn't taken for a good one) and checks it.
 */
#include "avatar_store.h"
#include "avatars.h"
#include "avatar_tones.h"
#include "bsp/bsp_board.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "esp_heap_caps.h"
#include "esp_partition.h"
#include "esp_rom_crc.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

_Static_assert(AVATAR_BASE_COUNT == AVATAR_COUNT, "avatar_tones.h is for another avatar set: tools/gen_avatar_tones.py");

#define AV_HEADER  16                   /**< a file's header, bytes */
#define AV_ONE     (AVATAR_SIZE * AVATAR_SIZE * 3)  /**< bytes per avatar: RGB565, then alpha */
#define AV_CHUNK   (64 * 1024)          /**< bytes read and written at a time */
#define AV_BOUNCE  (16 * 1024)          /**< the toned versions' read: bytes at a time, through internal RAM */

/** a file's header (16 bytes) */
typedef struct {
    char magic[4];                      /**< "AVTR" (the set's emoji) or "AVTT" (their tones) */
    uint16_t version;                   /**< the format: 1 */
    uint16_t count;                     /**< the avatars */
    uint16_t size;                      /**< their size, px */
    uint16_t zero;                      /**< 0 */
    uint32_t crc;                       /**< CRC-32 of the pixels */
} av_header_t;

/** a set of avatar pixels: where it is, on the card and in flash, and what it must be */
typedef struct {
    const char *label;                  /**< its partition */
    const char *file;                   /**< its file on the card */
    const char *magic;                  /**< its header's magic */
    uint16_t count;                     /**< its avatars */
    int first;                          /**< its first image's number (avatar_image()) */
} av_set_t;

/** the two sets: AV_SET_MAIN, AV_SET_TONES */
static const av_set_t SETS[AV_SETS] = {
    {"avatars", BSP_SD_MOUNT_POINT "/avatars.bin", "AVTR", AVATAR_COUNT, 0},
    {"avatars_hi", BSP_SD_MOUNT_POINT "/avatar_tones.bin", "AVTT", AVATAR_TONED, AVATAR_COUNT},
};

static lv_image_dsc_t *s_dsc;                       /**< AVATAR_ALL descriptors (PSRAM) */
static uint8_t *s_blank;                            /**< one transparent avatar */
static const uint8_t *s_pixels[AV_SETS];            /**< each set's pixels (mapped; read into PSRAM), NULL = none */
static esp_partition_mmap_handle_t s_map;           /**< the set's emoji's mapping (with s_pixels[AV_SET_MAIN]) */
static volatile int s_install;                      /**< 0 idle, 1 running, 2 done, 3 failed */
static volatile int s_install_set;                  /**< the set being installed */
static volatile uint32_t s_done;                    /**< bytes written by the install so far */
static volatile bool s_tones_loading;               /**< the toned versions are being read in (tones_task()) */

/**
 * @brief A set's pixels, in bytes.
 * @param[in] set  AV_SET_MAIN or AV_SET_TONES
 * @return them
 */
static uint32_t set_bytes(int set)
{
    return (uint32_t)SETS[set].count * AV_ONE;
}

/**
 * @brief A set's pixels' CRC-32, as this firmware expects them.
 * @param[in] set  AV_SET_MAIN or AV_SET_TONES
 * @return it
 */
static uint32_t set_crc(int set)
{
    return set == AV_SET_MAIN ? AVATAR_CRC : avatar_tones_crc();
}

/**
 * @brief The header matches this firmware's set.
 * @param[in] set  AV_SET_MAIN or AV_SET_TONES
 * @param[in] h    the header
 * @return true if so
 */
static bool is_header_ok(int set, const av_header_t *h)
{
    return !memcmp(h->magic, SETS[set].magic, 4) && h->version == 1 && h->count == SETS[set].count &&
           h->size == AVATAR_SIZE && h->crc == set_crc(set);
}

/**
 * @brief A set's partition.
 * @param[in] set  AV_SET_MAIN or AV_SET_TONES
 * @return it, or NULL (an older partition table: flash the board over USB once)
 */
static const esp_partition_t *partition(int set)
{
    return esp_partition_find_first(ESP_PARTITION_TYPE_DATA, ESP_PARTITION_SUBTYPE_ANY, SETS[set].label);
}

/**
 * @brief A set's partition, if it holds this firmware's set (its header).
 * @param[in] set  AV_SET_MAIN or AV_SET_TONES
 * @return it, or NULL
 */
static const esp_partition_t *partition_with_set(int set)
{
    const esp_partition_t *p = partition(set);
    av_header_t h;
    if (!p || p->size < AV_HEADER + set_bytes(set) || esp_partition_read(p, 0, &h, sizeof(h)) != ESP_OK ||
            !is_header_ok(set, &h)) {
        return NULL;
    }
    return p;
}

/**
 * @brief A set's descriptors at its pixels, or all at the blank one.
 * @param[in] set  AV_SET_MAIN or AV_SET_TONES
 */
static void point_images(int set)
{
    for (int i = 0; i < SETS[set].count; i++) {
        s_dsc[SETS[set].first + i].data = s_pixels[set] ? s_pixels[set] + (size_t)i * AV_ONE : s_blank;
    }
}

/**
 * @brief Maps the set's emoji, if the partition holds them.
 * @return true if it does
 */
static bool map_main(void)
{
    const esp_partition_t *p = partition_with_set(AV_SET_MAIN);
    const void *ptr;
    if (!p || esp_partition_mmap(p, 0, AV_HEADER + set_bytes(AV_SET_MAIN), ESP_PARTITION_MMAP_DATA, &ptr,
                                 &s_map) != ESP_OK) {
        return false;
    }
    s_pixels[AV_SET_MAIN] = (const uint8_t *)ptr + AV_HEADER;
    return true;
}

/**
 * @brief Reads the toned versions into PSRAM, checked against their CRC, then points the descriptors at them. Through a
 *        small internal buffer: reads past 16 MiB are plain flash reads, which pause the cache, and with the panel
 *        lit those make it flicker (cyan), so this runs before the panel starts (avatars_init()) or with the screen
 *        dark (after an install).
 */
static void tones_read(void)
{
    const int64_t t0 = esp_timer_get_time();
    const esp_partition_t *p = partition_with_set(AV_SET_TONES);
    const uint32_t n = set_bytes(AV_SET_TONES);
    uint8_t *px = p ? heap_caps_malloc(n, MALLOC_CAP_SPIRAM) : NULL;
    uint8_t *buf = px ? heap_caps_malloc(AV_BOUNCE, MALLOC_CAP_INTERNAL | MALLOC_CAP_DMA) : NULL;
    uint32_t crc = 0;
    bool ok = buf != NULL;
    for (uint32_t at = 0; ok && at < n; at += AV_BOUNCE) {
        const uint32_t k = n - at < AV_BOUNCE ? n - at : AV_BOUNCE;
        ok = esp_partition_read(p, AV_HEADER + at, buf, k) == ESP_OK;
        memcpy(px + at, buf, k);
        crc = esp_rom_crc32_le(crc, buf, k);
    }
    heap_caps_free(buf);
    if (ok && crc == avatar_tones_crc()) {
        s_pixels[AV_SET_TONES] = px;                /* (then the descriptors: a pointer each, read by LVGL as is) */
        point_images(AV_SET_TONES);
        printf("avatars: %d skin-tone versions read from avatars_hi (%d ms)\n", AVATAR_TONED,
               (int)((esp_timer_get_time() - t0) / 1000));
    } else {
        heap_caps_free(px);
        printf("avatars: no skin-tone versions (%s): avatar_tones.bin on the card installs them\n",
               !partition(AV_SET_TONES) ? "no avatars_hi partition: flash the board over USB" : "not in flash");
    }
}

/**
 * @brief tones_read() as a task on core 0 (after an install, the screen dark).
 * @param[in] arg  unused
 */
static void tones_task(void *arg)
{
    (void)arg;
    tones_read();
    s_tones_loading = false;
    vTaskDelete(NULL);
}

/** @brief Starts tones_task(), unless it runs or the toned versions are in. */
static void tones_load(void)
{
    if (s_tones_loading || s_pixels[AV_SET_TONES]) {
        return;
    }
    s_tones_loading = true;
    if (xTaskCreatePinnedToCore(tones_task, "avatar tones", 4096, NULL, 1, NULL, 0) != pdPASS) {
        s_tones_loading = false;
    }
}

/* (documented in avatar_store.h) */
bool avatars_init(void)
{
    if (s_dsc) {
        return s_pixels[AV_SET_MAIN] != NULL;
    }
    s_dsc = heap_caps_calloc(AVATAR_ALL, sizeof(*s_dsc), MALLOC_CAP_SPIRAM);
    s_blank = heap_caps_calloc(1, AV_ONE, MALLOC_CAP_SPIRAM);
    if (!s_dsc || !s_blank) {
        abort();    /* at start-up, with megabytes free */
    }
    for (int i = 0; i < AVATAR_ALL; i++) {
        s_dsc[i].header.magic = LV_IMAGE_HEADER_MAGIC;
        s_dsc[i].header.cf = LV_COLOR_FORMAT_RGB565A8;
        s_dsc[i].header.w = s_dsc[i].header.h = AVATAR_SIZE;
        s_dsc[i].header.stride = AVATAR_SIZE * 2;
        s_dsc[i].data_size = AV_ONE;
    }
    bool ok = map_main();
    point_images(AV_SET_MAIN);
    point_images(AV_SET_TONES);                     /* (blank unless tones_read() has them) */
    if (ok) {
        printf("avatars: %d from the flash's avatars partition\n", AVATAR_COUNT);
    } else {
        printf("avatars: not in flash (partition missing or another set): blank; avatars.bin on the card installs them\n");
    }
    tones_read();                                   /* (now, before the panel is lit: see tones_read()) */
    return ok;
}

const lv_image_dsc_t *avatar_image(int i)
{
    if (!s_dsc) {
        avatars_init();
    }
    return &s_dsc[i < 0 || i >= AVATAR_ALL ? 0 : i];
}

bool is_avatars_ready(void) { return s_pixels[AV_SET_MAIN] != NULL; }

bool is_avatar_tones_ready(void) { return s_pixels[AV_SET_TONES] != NULL; }

/**
 * @brief The install (a task on core 0): a set's file from the card into its partition, the header last, then
 *        checked against the CRC as written.
 * @param[in] arg  the set (AV_SET_MAIN or AV_SET_TONES)
 */
static void install_task(void *arg)
{
    const int set = (int)(intptr_t)arg;
    const esp_partition_t *p = partition(set);
    const uint32_t bytes = set_bytes(set), want_crc = set_crc(set);
    uint8_t *buf = heap_caps_malloc(AV_CHUNK, MALLOC_CAP_SPIRAM);
    FILE *f = fopen(SETS[set].file, "rb");
    av_header_t h;
    bool ok = p && buf && f && p->size >= AV_HEADER + bytes && fread(&h, 1, sizeof(h), f) == sizeof(h) &&
              is_header_ok(set, &h);
    if (ok) {
        printf("avatars: installing %s into the %s partition\n", SETS[set].file, SETS[set].label);
        /* all at once, quicker than sector by sector (the screen is dark meanwhile: the caller) */
        ok = esp_partition_erase_range(p, 0, (AV_HEADER + bytes + 0xFFF) & ~0xFFFu) == ESP_OK;
    }
    uint32_t crc = 0;
    for (uint32_t at = 0; ok && at < bytes;) {      /* the pixels, then (below) the header */
        size_t want = bytes - at < AV_CHUNK ? bytes - at : AV_CHUNK, n = fread(buf, 1, want, f);
        ok = n == want && esp_partition_write(p, AV_HEADER + at, buf, n) == ESP_OK;
        crc = esp_rom_crc32_le(crc, buf, n);
        at += n;
        s_done = at;
        if (!(at % (1024 * 1024))) {
            printf("avatars: %u MB written\n", (unsigned)(at >> 20));
        }
    }
    ok = ok && crc == want_crc;                     /* the file's pixels are the ones expected */
    if (ok) {                                       /* and they're in flash as they were read */
        crc = 0;
        for (uint32_t at = 0; ok && at < bytes; at += AV_CHUNK) {
            size_t n = bytes - at < AV_CHUNK ? bytes - at : AV_CHUNK;
            ok = esp_partition_read(p, AV_HEADER + at, buf, n) == ESP_OK;
            crc = esp_rom_crc32_le(crc, buf, n);
        }
        ok = ok && crc == want_crc && esp_partition_write(p, 0, &h, sizeof(h)) == ESP_OK;
    }
    if (f) {
        fclose(f);
    }
    heap_caps_free(buf);
    printf("avatars: install %s\n", ok ? "done" : "failed (the file isn't this firmware's?)");
    s_install = ok ? 2 : 3;
    vTaskDelete(NULL);
}

/* (documented in avatar_store.h) */
bool is_avatars_installable(int set)
{
    if (set < 0 || set >= AV_SETS || s_pixels[set] || s_install == 1 || !partition(set) ||
            (set == AV_SET_TONES && s_tones_loading)) {
        return false;
    }
    FILE *f = fopen(SETS[set].file, "rb");
    av_header_t h;
    bool ok = f && fread(&h, 1, sizeof(h), f) == sizeof(h) && is_header_ok(set, &h);
    if (f) {
        fclose(f);
    }
    return ok;
}

/* (documented in avatar_store.h) */
bool avatars_install(int set)
{
    if (!is_avatars_installable(set)) {
        return false;
    }
    s_install = 1;
    s_install_set = set;
    s_done = 0;
    if (xTaskCreatePinnedToCore(install_task, "avatars", 4096, (void *)(intptr_t)set, 1, NULL, 0) != pdPASS) {
        s_install = 0;
        return false;
    }
    return true;
}

/* (documented in avatar_store.h) */
int avatars_install_poll(uint32_t *done, uint32_t *total)
{
    if (done) {
        *done = s_done;
    }
    if (total) {
        *total = set_bytes(s_install_set);
    }
    if (s_install == 2) {                           /* written and checked: use it */
        s_install = 0;
        if (s_install_set == AV_SET_TONES) {
            tones_load();                           /* (read in: blank for a second more) */
            return 2;
        }
        if (!map_main()) {
            return 3;
        }
        point_images(AV_SET_MAIN);
        return 2;
    }
    if (s_install == 3) {
        s_install = 0;
        return 3;
    }
    return s_install;
}
