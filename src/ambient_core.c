/**
 * @file ambient_core.c
 * @ingroup ambient_core
 * @brief Ambient sounds: the flash image read into PSRAM at start-up, the reader task decoding each playing sound
 *        into its ring buffer, and the mix sfx.c's mixer pulls.
 */
#include "ambient_core.h"
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include "esp_heap_caps.h"
#include "esp_partition.h"
#include "esp_rom_crc.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include "opus/include/opus.h"
#include "sfx.h"

#define RING        32768                   /**< a sound's ring buffer, samples (1.4 s at 24 kHz; a power of 2) */
#define CHUNK       16384                   /**< decoded at a time, at most, samples (0.7 s) */
#define FRAME_MAX   960                     /**< the most one packet may decode to, samples (40 ms; the image's are 20 ms) */
#define BOUNCE      32768                   /**< the image read through this much internal RAM at a time */
#define FADE_S      0.3f                    /**< fading a sound in or out, s (ambient_fade_out(): longer) */
#define PERIOD_MS   50                      /**< the reader looks at the sounds this often */
#define PACK_MAGIC  "SNDP"                  /**< the sounds partition's image (tools/ambient_sounds.py) */
#define PACK_ENTRY  32                      /**< a sound's line in its table */

/** @brief Where a sound is: who owns its ring buffer. */
typedef enum {
    CH_IDLE,                                /**< silent; the reader may start it */
    CH_LIVE,                                /**< the reader fills the ring, the mixer plays it */
    CH_CLOSING,                             /**< faded out: the mixer is done with it, the reader empties it */
} ch_state_t;

/** @brief A sound being played (or not). */
typedef struct {
    int16_t *ring;                          /**< RING samples, PSRAM (made the first time it plays) */
    uint32_t head;                          /**< samples written, ever (the reader; atomic) */
    uint32_t tail;                          /**< samples played, ever (the mixer; atomic) */
    uint8_t state;                          /**< ch_state_t (atomic) */
    volatile bool on;                       /**< in the mix */
    volatile uint8_t vol;                   /**< 0..100 */
    volatile bool present;                  /**< it's in the flash */
    volatile bool failed;                   /**< it can't be decoded */
    uint32_t data_at;                       /**< its packets in the image, from (bytes) */
    uint32_t data_len;                      /**< and how many bytes */
    uint32_t samples;                       /**< its length, samples */
    uint16_t preskip;                       /**< samples to drop after a decoder reset */
    OpusDecoder *dec;                       /**< its decoder (PSRAM, made the first time it plays) */
    uint32_t next;                          /**< the next packet, from data_at (bytes) */
    uint32_t pos;                           /**< samples out since the loop's start */
    uint32_t skip;                          /**< still to drop (the pre-skip) */
    float gain;                             /**< the level now (the mixer's) */
    const uint8_t *icon;                    /**< its icon, read from the card (atomic; NULL: none) */
} chan_t;

/** the sounds, in the screen's order (the flash image: tools/ambient_sounds.py) */
static const ambient_sound_t AMBIENT[AMBIENT_COUNT] = {
    {"rain", "Rain"}, {"storm", "Storm"}, {"wind", "Wind"}, {"waves", "Waves"},
    {"stream", "Stream"}, {"birds", "Birds"}, {"night", "Summer night"}, {"train", "Train"},
    {"boat", "Boat"}, {"city", "City"}, {"cafe", "Coffee shop"}, {"fire", "Fireplace"},
    {"pink", "Pink noise"}, {"white", "White noise"},
};

static chan_t s_ch[AMBIENT_COUNT];          /**< the sounds' state */
static const uint8_t *s_pack;               /**< the sounds partition's image (PSRAM; NULL: none) */
static volatile bool s_playing;             /**< the mix is playing */
static volatile bool s_card_off;            /**< ambient_stop(): no card reads (icons) until the next look */
static volatile uint8_t s_master = 80;      /**< the mix's volume, % */
static volatile float s_fade_s = FADE_S;    /**< a fade now takes this long, s (FADE_S, or ambient_fade_out()'s) */
static volatile bool s_rescan;              /**< look for the icons (the screen opening: the card is mounted by then) */
static volatile uint32_t s_underruns;       /**< chunks a sound went short */
static SemaphoreHandle_t s_io;              /**< held while the card is read (ambient_stop() waits for it) */
static int16_t *s_pcm;                      /**< FRAME_MAX samples, one packet decoded (internal RAM) */
static TaskHandle_t s_task;                 /**< the reader */

/* (documented in ambient_core.h) */
const ambient_sound_t *ambient_sound(int i)
{
    return &AMBIENT[i];
}

/**
 * @brief Reads a little-endian number.
 * @param[in] p  its bytes
 * @param[in] n  2 or 4
 * @return it
 */
static uint32_t le(const uint8_t *p, int n)
{
    uint32_t v = 0;
    for (int i = n - 1; i >= 0; i--) {
        v = v << 8 | p[i];
    }
    return v;
}

/* (documented in ambient_core.h) */
bool ambient_pack_header(const uint8_t *h, ambient_pack_t *out)
{
    memset(out, 0, sizeof(*out));
    if (memcmp(h, PACK_MAGIC, 4) || le(h + 8, 4) > 64) {
        return false;
    }
    out->version = le(h + 4, 4);
    out->count = le(h + 8, 4);
    if (out->version == 1) {                        /* (the first images: no size, no CRC) */
        out->header = 12;
    } else if (out->version == 2) {
        out->header = AMBIENT_PACK_HEADER;
        out->size = le(h + 12, 4);
        out->crc = le(h + 16, 4);
        if (out->size < out->header + out->count * PACK_ENTRY) {
            return false;
        }
    } else {
        return false;
    }
    return true;
}

/* (documented in ambient_core.h) */
const esp_partition_t *ambient_partition(void)
{
    return esp_partition_find_first(ESP_PARTITION_TYPE_DATA, ESP_PARTITION_SUBTYPE_ANY, "sounds");
}

/* (documented in ambient_core.h) */
bool is_ambient_flashed(void)
{
    return __atomic_load_n(&s_pack, __ATOMIC_ACQUIRE) != NULL;
}

/* (documented in ambient_core.h) */
void ambient_load(void)
{
    const int64_t t0 = esp_timer_get_time();
    const esp_partition_t *p = ambient_partition();
    uint8_t h[AMBIENT_PACK_HEADER];
    ambient_pack_t info;
    if (s_pack || !p || esp_partition_read(p, 0, h, sizeof(h)) != ESP_OK || !ambient_pack_header(h, &info)) {
        if (!s_pack) {
            printf("ambient: no sounds in the flash (%s)\n",
                   p ? "make sounds, or sounds.bin in the card's root" : "no sounds partition: flash over USB");
        }
        return;
    }
    const uint32_t table = info.header + info.count * PACK_ENTRY;
    uint8_t *tab = malloc(table);
    uint32_t size = info.size ? info.size : table;
    bool ok = tab && esp_partition_read(p, 0, tab, table) == ESP_OK;
    for (uint32_t k = 0; ok && k < info.count; k++) {       /* (version 1: the image ends where its last sound does) */
        const uint8_t *e = tab + info.header + k * PACK_ENTRY;
        const uint32_t at = le(e + 8, 4), end = at + le(e + 12, 4);
        ok = end >= at && at >= table && (info.size ? end <= info.size : true);
        size = end > size ? end : size;
    }
    ok = ok && size <= p->size;
    uint8_t *img = ok ? heap_caps_malloc(size, MALLOC_CAP_SPIRAM) : NULL;
    uint8_t *buf = img ? heap_caps_malloc(BOUNCE, MALLOC_CAP_INTERNAL | MALLOC_CAP_DMA) : NULL;
    ok = buf != NULL;
    for (uint32_t at = 0; ok && at < size; at += BOUNCE) {   /* (past 16 MiB: plain reads, through internal RAM) */
        const uint32_t k = size - at < BOUNCE ? size - at : BOUNCE;
        ok = esp_partition_read(p, at, buf, k) == ESP_OK;
        memcpy(img + at, buf, k);
    }
    heap_caps_free(buf);
    if (ok && info.version >= 2 && esp_rom_crc32_le(0, img + info.header, size - info.header) != info.crc) {
        ok = false;
        printf("ambient: the sounds in the flash fail their check (sounds.bin in the card's root installs them)\n");
    }
    if (!ok) {
        heap_caps_free(img);
        free(tab);
        printf("ambient: the sounds partition can't be used\n");
        return;
    }
    /* the image first, then the sounds marked present: the reader may be running (after an install) */
    __atomic_store_n(&s_pack, img, __ATOMIC_RELEASE);
    for (uint32_t k = 0; k < info.count; k++) {
        const uint8_t *e = tab + info.header + k * PACK_ENTRY;
        for (int i = 0; i < AMBIENT_COUNT; i++) {
            if (strncmp((const char *)e, AMBIENT[i].key, 8)) {
                continue;
            }
            chan_t *c = &s_ch[i];
            c->data_at = le(e + 8, 4);
            c->data_len = le(e + 12, 4);
            c->samples = le(e + 16, 4);
            c->preskip = (uint16_t)le(e + 20, 2);
            __atomic_store_n(&c->present, c->samples >= CHUNK && c->data_len > 2, __ATOMIC_RELEASE);
        }
    }
    free(tab);
    printf("ambient: %d of %d sounds read from the flash (version %u), %u KB (%d ms)\n", ambient_present_count(),
           AMBIENT_COUNT, (unsigned)info.version, (unsigned)(size / 1024), (int)((esp_timer_get_time() - t0) / 1000));
}

/**
 * @brief The sound's next packet.
 * @param[in,out] c  the sound (next moves on)
 * @param[out] len  gets its length
 * @return its bytes (in the image), or NULL: at the end, or a bad image
 */
static const uint8_t *packet_next(chan_t *c, uint32_t *len)
{
    if (c->next + 2 > c->data_len) {
        return NULL;
    }
    const uint8_t *at = s_pack + c->data_at + c->next;
    uint32_t n = le(at, 2);
    if (!n || c->next + 2 + n > c->data_len) {
        return NULL;
    }
    c->next += 2 + n;
    *len = n;
    return at + 2;
}

/**
 * @brief Back to the sound's start: decoder reset, the pre-skip to drop again.
 * @param[in,out] c  the sound
 */
static void rewind_sound(chan_t *c)
{
    opus_decoder_ctl(c->dec, OPUS_RESET_STATE);
    c->next = 0;
    c->pos = 0;
    c->skip = c->preskip;
}

/**
 * @brief Tops up a sound's ring buffer by up to CHUNK samples, decoding its packets (round to the start once
 *        its samples are out: the loop is sample-exact).
 * @param[in,out] c  the sound
 * @return false: it can't be decoded (c->failed is set)
 */
static bool fill(chan_t *c)
{
    uint32_t head = c->head, got = 0;
    if (__atomic_load_n(&c->state, __ATOMIC_ACQUIRE) == CH_LIVE
            && RING - (head - __atomic_load_n(&c->tail, __ATOMIC_ACQUIRE)) < CHUNK) {
        return true;    /* (in batches: libopus runs from flash, and its code stays cached; 3x cheaper than 0.2 s) */
    }
    while (got < CHUNK && RING - (head - __atomic_load_n(&c->tail, __ATOMIC_ACQUIRE)) >= FRAME_MAX) {
        if (c->pos >= c->samples) {
            rewind_sound(c);
        }
        uint32_t len;
        const uint8_t *pkt = packet_next(c, &len);
        if (!pkt) {
            if (c->next == 0 || c->pos == 0) {
                c->failed = true;           /* (not one packet: no good) */
                c->next = c->pos = 0;       /* (tried again: from the start) */
                return false;
            }
            rewind_sound(c);                /* (the packets ran out first: round again) */
            continue;
        }
        int n = opus_decode(c->dec, pkt, (opus_int32)len, s_pcm, FRAME_MAX, 0);
        if (n < 0) {
            c->failed = true;
            c->next = c->pos = 0;
            return false;
        }
        int from = 0;
        if (c->skip) {
            from = c->skip < (uint32_t)n ? (int)c->skip : n;
            c->skip -= from;
        }
        for (int k = from; k < n && c->pos < c->samples; k++, c->pos++) {
            c->ring[(head + got++) & (RING - 1)] = s_pcm[k];
        }
    }
    __atomic_store_n(&c->head, head + got, __ATOMIC_RELEASE);
    return true;
}

/**
 * @brief A sound's decoder and buffers, the first time it plays.
 * @param[in,out] c  the sound
 * @return false: no memory
 */
static bool chan_alloc(chan_t *c)
{
    if (!c->ring) {
        c->ring = heap_caps_malloc(RING * sizeof(int16_t), MALLOC_CAP_SPIRAM);
    }
    if (!c->dec) {
        OpusDecoder *d = heap_caps_malloc(opus_decoder_get_size(1), MALLOC_CAP_SPIRAM);
        if (d && opus_decoder_init(d, (opus_int32)sfx_rate(), 1) != OPUS_OK) {
            heap_caps_free(d);
            d = NULL;
        }
        c->dec = d;
    }
    return c->ring && c->dec;
}

/**
 * @brief Reads a sound's icon file (`AMBIENT_DIR/<key>.a8`), if it's there and the right size.
 * @param[in] i  the sound
 * @return the icon (PSRAM), or NULL
 */
static uint8_t *icon_read(int i)
{
    char path[64];
    snprintf(path, sizeof(path), "%s/%s.a8", AMBIENT_DIR, AMBIENT[i].key);
    int fd = open(path, O_RDONLY);
    if (fd < 0) {
        return NULL;
    }
    const int n = AMBIENT_ICON * AMBIENT_ICON;
    uint8_t *buf = heap_caps_malloc(n + 1, MALLOC_CAP_SPIRAM);
    if (buf && read(fd, buf, n + 1) != n) {         /* (one more: a bigger file isn't an icon) */
        heap_caps_free(buf);
        buf = NULL;
    }
    close(fd);
    return buf;
}

/**
 * @brief Reads the icons not read yet from the card.
 */
static void scan(void)
{
    for (int i = 0; i < AMBIENT_COUNT; i++) {
        if (__atomic_load_n(&s_ch[i].icon, __ATOMIC_ACQUIRE)) {
            continue;
        }
        xSemaphoreTake(s_io, portMAX_DELAY);
        uint8_t *ic = s_card_off ? NULL : icon_read(i);
        xSemaphoreGive(s_io);
        __atomic_store_n(&s_ch[i].icon, ic, __ATOMIC_RELEASE);
    }
}

/**
 * @brief The reader: starts the sounds wanted, keeps their rings topped up, empties the faded ones.
 * @param[in] arg  unused
 */
static void reader_task(void *arg)
{
    for (;;) {
        if (s_rescan) {
            s_rescan = false;
            scan();
        }
        for (int i = 0; i < AMBIENT_COUNT; i++) {
            chan_t *c = &s_ch[i];
            uint8_t st = __atomic_load_n(&c->state, __ATOMIC_ACQUIRE);
            bool want = s_playing && c->on && c->present && !c->failed;
            if (st == CH_CLOSING) {                       /* the mixer let go of it */
                c->head = c->tail = 0;                    /* (it carries on from where it was, next time) */
                __atomic_store_n(&c->state, CH_IDLE, __ATOMIC_RELEASE);
            } else if (st == CH_IDLE && want) {
                if (chan_alloc(c)) {
                    if (!c->pos && !c->next) {
                        rewind_sound(c);                  /* (the first time) */
                    }
                    if (fill(c)) {
                        __atomic_store_n(&c->state, CH_LIVE, __ATOMIC_RELEASE);
                        sfx_wake();                       /* (an idle mixer is asleep) */
                    }
                }
            } else if (st == CH_LIVE) {
                fill(c);                                  /* (also while it fades out: a fade may outlast the ring) */
            }
        }
        ulTaskNotifyTake(pdTRUE, pdMS_TO_TICKS(PERIOD_MS));
    }
}

/**
 * @brief Wakes the reader at once (a sound on, the mix played).
 */
static void reader_poke(void)
{
    if (s_task) {
        xTaskNotifyGive(s_task);
    }
}

/* (documented in ambient_core.h) */
void ambient_init(void)
{
    if (s_task) {
        return;
    }
    for (int i = 0; i < AMBIENT_COUNT; i++) {
        s_ch[i].vol = AMBIENT_VOL_DEFAULT;
    }
    s_io = xSemaphoreCreateMutex();
    s_pcm = heap_caps_malloc(FRAME_MAX * sizeof(int16_t), MALLOC_CAP_INTERNAL);
    if (!s_io || !s_pcm) {
        return;
    }
    /* core 0 with the mixer, below it (5). libopus keeps its scratch on the stack (VAR_ARRAYS): at most ~8 KB
       seen (devctl sounds); internal RAM is tight (MP4 export wants a 52 KB block), so not more than that */
    xTaskCreatePinnedToCore(reader_task, "ambient", 12288, NULL, 3, &s_task, 0);
}

/* (documented in ambient_core.h) */
void ambient_rescan(void)
{
    s_card_off = false;                     /* (the screen opening: the card is back, if it was away) */
    s_rescan = true;
    reader_poke();
}

/* (documented in ambient_core.h) */
bool is_ambient_present(int i)
{
    return s_ch[i].present;
}

/* (documented in ambient_core.h) */
const uint8_t *ambient_icon(int i)
{
    return __atomic_load_n(&s_ch[i].icon, __ATOMIC_ACQUIRE);
}

/* (documented in ambient_core.h) */
int ambient_present_count(void)
{
    int n = 0;
    for (int i = 0; i < AMBIENT_COUNT; i++) {
        n += s_ch[i].present;
    }
    return n;
}

/* (documented in ambient_core.h) */
void ambient_set_on(int i, bool on)
{
    s_ch[i].on = on;
    if (on) {
        s_ch[i].failed = false;             /* (tried again) */
    }
    reader_poke();
}

/* (documented in ambient_core.h) */
bool is_ambient_on(int i)
{
    return s_ch[i].on;
}

/* (documented in ambient_core.h) */
void ambient_set_volume(int i, uint8_t percent)
{
    s_ch[i].vol = percent > 100 ? 100 : percent;
}

/* (documented in ambient_core.h) */
uint8_t ambient_volume(int i)
{
    return s_ch[i].vol;
}

/* (documented in ambient_core.h) */
void ambient_set_master(uint8_t percent)
{
    s_master = percent > 100 ? 100 : percent;
}

/* (documented in ambient_core.h) */
uint8_t ambient_master(void)
{
    return s_master;
}

/* (documented in ambient_core.h) */
void ambient_play(bool on)
{
    if (on) {
        s_fade_s = FADE_S;                  /* (after ambient_fade_out(): quick again) */
    }
    s_playing = on;
    reader_poke();
}

/* (documented in ambient_core.h) */
void ambient_fade_out(uint32_t ms)
{
    if (!s_playing) {
        return;
    }
    s_fade_s = ms / 1000.0f;
    s_playing = false;
}

/* (documented in ambient_core.h) */
bool is_ambient_playing(void)
{
    return s_playing;
}

/* (documented in ambient_core.h) */
bool is_ambient_failed(int i)
{
    return s_ch[i].failed;
}

/* (documented in ambient_core.h) */
void ambient_stop(void)
{
    s_card_off = true;                      /* (scan() checks it once it has the card; the sounds play on) */
    if (s_io && xSemaphoreTake(s_io, pdMS_TO_TICKS(1000)) == pdTRUE) {
        xSemaphoreGive(s_io);
    }
}

/* (documented in ambient_core.h) */
void ambient_get_text(char *buf, int n)
{
    int len = 0;
    buf[0] = 0;
    for (int i = 0; i < AMBIENT_COUNT && len < n; i++) {
        if (s_ch[i].on || s_ch[i].vol != AMBIENT_VOL_DEFAULT) {
            len += snprintf(buf + len, n - len, "%s%s:%u:%d", len ? "," : "", AMBIENT[i].key,
                            (unsigned)s_ch[i].vol, s_ch[i].on ? 1 : 0);
        }
    }
}

/* (documented in ambient_core.h) */
void ambient_set_text(const char *text)
{
    for (int i = 0; i < AMBIENT_COUNT; i++) {
        s_ch[i].on = false;
        s_ch[i].vol = AMBIENT_VOL_DEFAULT;
    }
    while (text && *text) {
        char key[16];
        unsigned vol;
        int on, used = 0;
        if (sscanf(text, "%15[a-z]:%u:%d%n", key, &vol, &on, &used) == 3 && used) {
            for (int i = 0; i < AMBIENT_COUNT; i++) {
                if (!strcmp(key, AMBIENT[i].key)) {
                    s_ch[i].vol = vol > 100 ? 100 : (uint8_t)vol;
                    s_ch[i].on = on != 0;
                }
            }
        }
        const char *next = strchr(text, ',');
        text = next ? next + 1 : NULL;
    }
}

/* (documented in ambient_core.h) */
bool ambient_mix(float *acc, int frames)
{
    const float step = 1.0f / (s_fade_s * (float)sfx_rate());
    const float m = s_playing ? s_master / 100.0f : 0.0f;
    bool any = false;
    for (int i = 0; i < AMBIENT_COUNT; i++) {
        chan_t *c = &s_ch[i];
        if (__atomic_load_n(&c->state, __ATOMIC_ACQUIRE) != CH_LIVE) {
            continue;
        }
        float v = c->vol / 100.0f;
        float target = c->on && !c->failed ? m * m * v * v : 0.0f;   /* (squared: even steps to the ear) */
        if (target == 0.0f && c->gain == 0.0f) {
            __atomic_store_n(&c->state, CH_CLOSING, __ATOMIC_RELEASE);   /* faded out: the reader's again */
            continue;
        }
        any = true;
        uint32_t tail = c->tail, avail = __atomic_load_n(&c->head, __ATOMIC_ACQUIRE) - tail;
        float g = c->gain;
        int f = 0;
        for (; f < frames && avail; f++, avail--) {
            g = g < target ? (g + step > target ? target : g + step) : (g - step < target ? target : g - step);
            acc[f] += c->ring[tail++ & (RING - 1)] * (g / 32768.0f);
        }
        if (f < frames) {
            s_underruns++;
            if (target == 0.0f) {
                g = 0.0f;                   /* (fading out anyway: done) */
            }
        }
        c->gain = g;
        __atomic_store_n(&c->tail, tail, __ATOMIC_RELEASE);
    }
    return any;
}

/* (documented in ambient_core.h) */
uint32_t ambient_underruns(void)
{
    return s_underruns;
}

/* (documented in ambient_core.h) */
uint32_t ambient_decode_us(void)
{
    if (!s_task) {
        return 0;
    }
    TaskStatus_t st;
    vTaskGetInfo(s_task, &st, pdFALSE, eRunning);   /* (esp_timer µs, preemption left out) */
    return (uint32_t)st.ulRunTimeCounter;
}

/* (documented in ambient_core.h) */
uint32_t ambient_stack_left(void)
{
    return s_task ? (uint32_t)uxTaskGetStackHighWaterMark(s_task) : 0;
}
