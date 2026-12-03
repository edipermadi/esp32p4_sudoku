/**
 * @file ambient_core.c
 * @ingroup ambient_core
 * @brief Ambient sounds: the reader task filling each playing sound's ring buffer from the card, and the
 *        mix sfx.c's mixer pulls.
 */
#include "ambient_core.h"
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#include "esp_heap_caps.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include "sfx.h"

#define RING        65536                   /**< a sound's ring buffer, samples (2.7 s at 24 kHz; a power of 2) */
#define CHUNK       16384                   /**< read at a time, samples (0.7 s): the ring is topped up when it has room */
#define FADE_S      0.3f                    /**< fading a sound in or out, s (ambient_fade_out(): longer) */
#define PERIOD_MS   50                      /**< the reader looks at the sounds this often */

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
    volatile bool present;                  /**< its file is on the card */
    volatile bool failed;                   /**< its file can't be read or played */
    uint32_t data_off;                      /**< the file's samples start here, bytes (0: not read yet) */
    uint32_t data_len;                      /**< and are this many */
    uint32_t pos;                           /**< the next sample to read */
    float gain;                             /**< the level now (the mixer's) */
    const uint8_t *icon;                    /**< its icon, read from the card (atomic; NULL: none) */
} chan_t;

/** the sounds, in the screen's order (their files: tools/ambient_sounds.py) */
static const ambient_sound_t AMBIENT[AMBIENT_COUNT] = {
    {"rain", "Rain"}, {"storm", "Storm"}, {"wind", "Wind"}, {"waves", "Waves"},
    {"stream", "Stream"}, {"birds", "Birds"}, {"night", "Summer night"}, {"train", "Train"},
    {"boat", "Boat"}, {"city", "City"}, {"cafe", "Coffee shop"}, {"fire", "Fireplace"},
    {"pink", "Pink noise"}, {"white", "White noise"},
};

static chan_t s_ch[AMBIENT_COUNT];          /**< the sounds' state */
static volatile bool s_playing;             /**< the mix is playing */
static volatile bool s_card_off;            /**< ambient_stop(): no more reads until the mix plays again */
static volatile uint8_t s_master = 80;      /**< the mix's volume, % */
static volatile float s_fade_s = FADE_S;    /**< a fade now takes this long, s (FADE_S, or ambient_fade_out()'s) */
static volatile bool s_rescan;              /**< look for the files (the screen opening: the card is mounted by then) */
static volatile bool s_scanned;             /**< looked at least once */
static volatile uint32_t s_underruns;       /**< chunks a sound went short */
static SemaphoreHandle_t s_io;              /**< held while a file is read (ambient_stop() waits for it) */
static int16_t *s_tmp;                      /**< CHUNK samples read before going into a ring (PSRAM) */
static TaskHandle_t s_task;                 /**< the reader */

/* (documented in ambient_core.h) */
const ambient_sound_t *ambient_sound(int i)
{
    return &AMBIENT[i];
}

/**
 * @brief A sound's file.
 * @param[in] i  the sound
 * @param[out] buf  gets the path
 * @param[in] n  its size
 */
static void sound_path(int i, char *buf, size_t n)
{
    snprintf(buf, n, "%s/%s.wav", AMBIENT_DIR, AMBIENT[i].key);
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

/**
 * @brief Finds a WAV file's samples: 16-bit mono PCM at the speaker's rate, or it won't do.
 * @param[in] fd  the file, at its start
 * @param[in,out] c  gets data_off and data_len
 * @return false: not such a file
 */
static bool wav_parse(int fd, chan_t *c)
{
    uint8_t h[512];
    int n = read(fd, h, sizeof(h));
    if (n < 44 || memcmp(h, "RIFF", 4) || memcmp(h + 8, "WAVE", 4)) {
        return false;
    }
    bool fmt_ok = false;
    for (int p = 12; p + 8 <= n;) {
        uint32_t sz = le(h + p + 4, 4);
        if (!memcmp(h + p, "fmt ", 4) && p + 24 <= n) {
            fmt_ok = le(h + p + 8, 2) == 1 && le(h + p + 10, 2) == 1 && le(h + p + 12, 4) == sfx_rate()
                     && le(h + p + 22, 2) == 16;
        } else if (!memcmp(h + p, "data", 4)) {
            c->data_off = (uint32_t)p + 8;
            c->data_len = sz / 2;
            return fmt_ok && c->data_len >= CHUNK / 4;
        }
        p += 8 + sz + (sz & 1);
    }
    return false;
}

/**
 * @brief Tops up a sound's ring buffer by up to CHUNK samples: opens its file, reads (round to the
 *        start at its end), closes it.
 * @param[in,out] c  the sound
 * @param[in] i  its number
 * @return false: the file is gone or no good (c->failed is set)
 */
static bool fill(chan_t *c, int i)
{
    uint32_t head = c->head, tail = __atomic_load_n(&c->tail, __ATOMIC_ACQUIRE);
    uint32_t want = RING - (head - tail);
    if (want > CHUNK) {
        want = CHUNK;
    }
    if (!want) {
        return true;
    }
    xSemaphoreTake(s_io, portMAX_DELAY);
    if (s_card_off) {                       /* (ambient_stop(): the card may be going) */
        xSemaphoreGive(s_io);
        return true;
    }
    char path[64];
    sound_path(i, path, sizeof(path));
    int fd = open(path, O_RDONLY);
    bool ok = fd >= 0 && (c->data_off || wav_parse(fd, c));
    uint32_t got = 0;
    while (ok && got < want) {
        if (c->pos >= c->data_len) {
            c->pos = 0;                     /* the loop's start again */
        }
        uint32_t n = want - got;
        if (n > c->data_len - c->pos) {
            n = c->data_len - c->pos;
        }
        ok = lseek(fd, (off_t)(c->data_off + c->pos * 2), SEEK_SET) >= 0
             && read(fd, s_tmp + got, n * 2) == (ssize_t)(n * 2);
        c->pos += n;
        got += n;
    }
    if (fd >= 0) {
        close(fd);
    }
    xSemaphoreGive(s_io);
    if (!ok) {
        c->failed = true;
        return false;
    }
    for (uint32_t k = 0; k < got; k++) {
        c->ring[(head + k) & (RING - 1)] = s_tmp[k];
    }
    __atomic_store_n(&c->head, head + got, __ATOMIC_RELEASE);
    return true;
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
 * @brief Looks for the sounds' files (their header is read again when they next play) and reads the icons
 *        not read yet.
 */
static void scan(void)
{
    for (int i = 0; i < AMBIENT_COUNT; i++) {
        if (!__atomic_load_n(&s_ch[i].icon, __ATOMIC_ACQUIRE)) {
            xSemaphoreTake(s_io, portMAX_DELAY);
            uint8_t *ic = icon_read(i);
            xSemaphoreGive(s_io);
            __atomic_store_n(&s_ch[i].icon, ic, __ATOMIC_RELEASE);
        }
        char path[64];
        sound_path(i, path, sizeof(path));
        struct stat st;
        chan_t *c = &s_ch[i];
        c->present = stat(path, &st) == 0 && S_ISREG(st.st_mode) && st.st_size > 44;
        if (__atomic_load_n(&c->state, __ATOMIC_ACQUIRE) == CH_IDLE) {
            c->failed = false;              /* (one playing keeps its file as it was read) */
            c->data_off = c->data_len = c->pos = 0;
        }
    }
    s_scanned = true;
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
                c->head = c->tail = 0;
                __atomic_store_n(&c->state, CH_IDLE, __ATOMIC_RELEASE);
            } else if (st == CH_IDLE && want) {
                if (!c->ring) {
                    c->ring = heap_caps_malloc(RING * sizeof(int16_t), MALLOC_CAP_SPIRAM);
                }
                if (c->ring && fill(c, i)) {
                    __atomic_store_n(&c->state, CH_LIVE, __ATOMIC_RELEASE);
                    sfx_wake();                           /* (an idle mixer is asleep) */
                }
            } else if (st == CH_LIVE) {
                fill(c, i);                               /* (also while it fades out: a fade may outlast the ring) */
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
    s_tmp = heap_caps_malloc(CHUNK * sizeof(int16_t), MALLOC_CAP_SPIRAM);
    if (!s_io || !s_tmp) {
        return;
    }
    /* core 0 with the mixer, below it (5): a read may take a few ms */
    xTaskCreatePinnedToCore(reader_task, "ambient", 4096, NULL, 3, &s_task, 0);
}

/* (documented in ambient_core.h) */
void ambient_rescan(void)
{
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
        s_card_off = false;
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
    s_playing = false;
    s_card_off = true;                      /* (fill() checks it once it has the card) */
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
