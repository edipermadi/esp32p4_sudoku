/**
 * @file ui_spectrum.c
 * @ingroup ui_spectrum
 * @brief The Spectrum analyzer and Note spectrum screen: the microphones' spectrum, by frequency or by MIDI note,
 *        as bars or as a waterfall (a tap switches).
 *
 * One screen, two kinds (spectrum_ui_set_notes()). By frequency, at the speaker's 24 kHz:
 * The worker (core 0) reads the microphones 512 frames at a time, keeps the last 1024 samples, and for each
 * block makes their spectrum (spectrum_core.c), spreads it over the graph's columns on a log axis and puts
 * the columns' levels (0..255) in a small ring; the screen's timer (core 1, the LVGL task) takes what's new.
 * By note, A2 to C8 (at the same 24 kHz): the samples go through the note analysis (notes_t) and every 480 of
 * them each note's level goes in the ring, spread over its columns, with the notes sounding; under the graph a
 * strip of piano keys lights them.
 *
 * The graph is a picture of its own (RGB565, PSRAM) shown by two images. The bars repaint only the pixels
 * that changed, column by column. The waterfall never moves its rows: the picture is a ring of rows, a new
 * row goes in above the top one, and the two images show the ring from the top row down and then from the
 * ring's start (each row is 64-byte aligned, so the images' data can start at any row). What changed is
 * flushed from the CPU's cache before it is redrawn (LVGL's PPA draw unit reads it by DMA).
 */
#include "ui_spectrum.h"
#include "ui_internal.h"
#include "spectrum_core.h"
#include "gibberlink.h"
#include "bsp/bsp_board.h"
#include "esp_cache.h"
#include "esp_heap_caps.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/semphr.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

#define PLOT_X      8                   /**< the graph's left, px */
#define PLOT_Y      72                  /**< its top */
#define PLOT_W      704                 /**< its width (a row: 1408 bytes, 22 cache lines) */
#define PLOT_H      528                 /**< its height */
#define F_LO        40.0f               /**< the axis' left edge, Hz (the right: half the sample rate) */
#define DB_FLOOR    (-100.0f)           /**< the level at the graph's bottom (and black in the waterfall), dBFS */
#define DB_TOP      (-20.0f)            /**< at its top (white), dBFS */
#define HOP         512                 /**< frames read a block (a spectrum each) */
#define RING        16                  /**< spectra waiting for the screen */
#define TICK_MS     33                  /**< the screen's timer, ms */
#define FALL_PX     6                   /**< a bar falls back at most this a tick, px */
#define PEAK_HOLD   24                  /**< a peak mark holds this many ticks */
#define PEAK_FALL   3                   /**< then falls this a tick, px */
#define PEAK_PX     3                   /**< a peak mark's thickness, px */
#define STOP_WAIT_MS 600                /**< leaving waits at most this for the worker to let the mics go */
#define NOTE_LO     45                  /**< the lowest note shown: A2, 110 Hz */
#define NOTE_HI     108                 /**< the highest: C8, 4186 Hz */
#define NOTES       (NOTE_HI - NOTE_LO + 1)   /**< the notes shown: 64, 11 px each */
#define NT_READ     240                 /**< frames read at a time (10 ms) */
#define NT_HOP      480                 /**< the notes' levels each this many samples (50 a second) */
#define NT_SHOWN    6                   /**< the notes sounding named under the graph, at most */
#define NT_WITHIN   30.0f               /**< a note sounding is within this of the loudest, dB */
#define NT_FLOOR    (-70.0f)            /**< and at least this loud (the room's noise: about -75 to -85), dBFS */
#define NT_RISE     6.0f                /**< and this over the notes either side, dB */
#define KEYS_H      10                  /**< the piano keys' strip's height, px */
#define SETTLE_MS   300                 /**< Gibberlink just paused: its worker lets the mics go within one 200 ms read */

/* ---- the worker's side (core 0) and what it hands over */
static TaskHandle_t s_task;             /**< the worker (NULL: none) */
static volatile bool s_run;             /**< the worker should go on */
static SemaphoreHandle_t s_done;        /**< given by the worker as it ends */
static portMUX_TYPE s_mux = portMUX_INITIALIZER_UNLOCKED;   /**< guards s_wr, s_peak_* */
static uint8_t *s_ring;                 /**< RING rows of PLOT_W levels, 0..255 */
static volatile uint32_t s_wr;          /**< spectra made (the ring's next row: s_wr % RING) */
static float s_peak_hz, s_peak_db;      /**< the last spectrum's loudest frequency and its level (under s_mux) */
static volatile uint32_t s_rate;        /**< the sample rate the axis is drawn for, Hz */
static volatile int s_mic_err;          /**< the microphones wouldn't start (esp_err_t; 0: fine) */
static volatile bool s_settle;          /**< the worker waits SETTLE_MS first (Gibberlink just paused) */
static int s_sounding[NT_SHOWN];        /**< the notes sounding, low to high (under s_mux) */
static int s_sounding_n;                /**< how many (under s_mux) */
static volatile bool s_is_notes;        /**< the kind: by note (else by frequency); set while not shown */

/* ---- the screen's side (the LVGL task) */
static uint16_t *s_buf;                 /**< the graph's picture (PLOT_W x PLOT_H, RGB565, PSRAM) */
static lv_image_dsc_t s_dsc[2];         /**< the two images' views of it */
static lv_obj_t *s_img[2];              /**< the images (waterfall: the ring from the top row, then from row 0) */
static lv_obj_t *s_plot;                /**< the graph's area (a tap switches the view) */
static lv_obj_t *s_db_lbl[4];           /**< the bars' dB marks */
static lv_obj_t *s_axis;                /**< the frequency marks' row */
static lv_obj_t *s_title;               /**< the title */
static lv_obj_t *s_keys;                /**< the piano keys' strip (by note) */
static uint16_t *s_keys_buf;            /**< its picture (PLOT_W x KEYS_H, RGB565, PSRAM) */
static lv_image_dsc_t s_keys_dsc;       /**< as an image */
static uint8_t s_lit[NOTE_COUNT];       /**< the keys lit as drawn */
static lv_obj_t *s_peak_lbl;            /**< "Peak ..." or the notes sounding */
static lv_obj_t *s_hint_lbl;            /**< what a tap does */
static lv_timer_t *s_timer;             /**< tick(), while shown */
static bool s_is_waterfall;             /**< the view */
static bool s_is_shown;                 /**< the screen is loaded */
static bool s_is_gibber_paused;         /**< Gibberlink was on, paused for this screen */
static uint32_t s_rd;                   /**< spectra taken from the ring */
static int s_top;                       /**< the waterfall: the ring row shown at the top */
static uint32_t s_drawn_rate;           /**< the rate the marks and grid were made for */
static int s_peak_tick;                 /**< ticks since "Peak" was written */
/** @brief The screen's tables (in PSRAM with the picture: internal RAM is tight). */
typedef struct {
    int16_t bar[PLOT_W];                /**< each column's bar as drawn, px from the bottom */
    int16_t pk[PLOT_W];                 /**< its peak mark, px from the bottom */
    uint8_t hold[PLOT_W];               /**< ticks the mark still holds */
    uint8_t gx[PLOT_W];                 /**< a column is a grid line */
    uint8_t gy[PLOT_H];                 /**< a row is */
    uint16_t grad[PLOT_H];              /**< a bar's colour at each height (from the bottom) */
    uint16_t heat[256];                 /**< the waterfall's colours, by level */
} tables_t;
static tables_t *s_t;                   /**< them (allocated with s_buf) */
static uint16_t s_bg, s_grid, s_mark;   /**< the graph's background, grid and peak marks */

/** @brief The frequency marks under the graph, Hz. */
static const int MARK_HZ[] = {50, 100, 200, 500, 1000, 2000, 5000, 10000};
#define MARKS ((int)(sizeof(MARK_HZ) / sizeof(MARK_HZ[0])))   /**< how many */
#define NOTE_MARKS 6                    /**< by note: C3 to C8 */
#define AXIS_LABELS MARKS               /**< the marks' labels made (the more of the two) */

/**
 * @brief A note's first column.
 * @param[in] n  NOTE_LO..NOTE_HI + 1 (NOTE_HI + 1: the right edge)
 * @return the column
 */
static int note_col(int n)
{
    return (n - NOTE_LO) * PLOT_W / NOTES;
}

/**
 * @brief An RGB888 colour as RGB565.
 * @param[in] rgb  0xRRGGBB
 * @return it
 */
static uint16_t c565(uint32_t rgb)
{
    return lv_color_to_u16(lv_color_hex(rgb));
}

/**
 * @brief The axis' right edge: half the sample rate, a little in.
 * @param[in] rate  the sample rate, Hz
 * @return Hz
 */
static float f_hi(uint32_t rate)
{
    return (float)rate * 0.5f * 0.98f;
}

/* ================================================================ the worker */

/**
 * @brief The worker (core 0): the microphones read, a spectrum each HOP frames, its columns into the ring.
 *        Starts the microphones again if they were stopped under it (Gibberlink's worker letting them go).
 * @param[in] arg  unused
 */
static void worker(void *arg)
{
    /* (in PSRAM, cached: internal RAM is tight, and what's left of it can be the slow LP RAM) */
    spec_t *sp = heap_caps_malloc(sizeof(spec_t), MALLOC_CAP_SPIRAM);
    int16_t *raw = heap_caps_malloc(HOP * 2 * sizeof(int16_t), MALLOC_CAP_SPIRAM);
    int16_t *pcm = heap_caps_calloc(SPEC_N, sizeof(int16_t), MALLOC_CAP_SPIRAM);
    float *db = heap_caps_malloc(SPEC_BINS * sizeof(float), MALLOC_CAP_SPIRAM);
    float *cols = heap_caps_malloc(PLOT_W * sizeof(float), MALLOC_CAP_SPIRAM);
    spec_col_t *plan = heap_caps_malloc(PLOT_W * sizeof(spec_col_t), MALLOC_CAP_SPIRAM);
    uint32_t plan_rate = 0;                         /* the rate the plan is for */
    if (!sp || !raw || !pcm || !db || !cols || !plan) {
        s_mic_err = ESP_ERR_NO_MEM;
        s_run = false;
    } else {
        spec_init(sp);
    }
    bool mic = false;
    if (s_settle) {
        vTaskDelay(pdMS_TO_TICKS(SETTLE_MS));      /* (else its worker stops the mics just after they start) */
    }
    while (s_run) {
        if (!mic) {
            esp_err_t err = bsp_mic_start();
            if (err != ESP_OK) {
                s_mic_err = err;
                vTaskDelay(pdMS_TO_TICKS(500));
                continue;
            }
            s_mic_err = 0;
            mic = true;
        }
        size_t got = 0;
        esp_err_t err = bsp_mic_read(raw, HOP, &got, 100);
        if (err == ESP_ERR_INVALID_STATE) {
            mic = false;                            /* (stopped under us) */
            continue;
        }
        if (err != ESP_OK || got < HOP) {
            continue;
        }
        memmove(pcm, pcm + HOP, (SPEC_N - HOP) * sizeof(int16_t));
        for (int i = 0; i < HOP; i++) {
            pcm[SPEC_N - HOP + i] = (int16_t)((raw[2 * i] + raw[2 * i + 1]) / 2);   /* MIC1 and MIC2 */
        }
        spec_run(sp, pcm, db);
        uint32_t rate = bsp_audio_sample_rate();
        s_rate = rate;
        if (rate != plan_rate) {
            spec_plan((float)rate, F_LO, f_hi(rate), PLOT_W, plan);
            plan_rate = rate;
        }
        spec_apply(db, plan, PLOT_W, cols);
        uint8_t *row = s_ring + (s_wr % RING) * PLOT_W;
        for (int x = 0; x < PLOT_W; x++) {
            row[x] = spec_level(cols[x], DB_FLOOR, DB_TOP);
        }
        float hz, pk = spec_peak(db, (float)rate, F_LO, &hz);
        portENTER_CRITICAL(&s_mux);
        s_peak_hz = hz;
        s_peak_db = pk;
        s_wr = s_wr + 1;
        portEXIT_CRITICAL(&s_mux);
        vTaskDelay(1);                              /* (core 0's idle task runs: the watchdog; ~1.3 ms of sums a block) */
    }
    if (mic) {
        bsp_mic_stop();
    }
    heap_caps_free(sp);
    heap_caps_free(raw);
    heap_caps_free(pcm);
    heap_caps_free(db);
    heap_caps_free(cols);
    heap_caps_free(plan);
    s_task = NULL;
    xSemaphoreGive(s_done);
    vTaskDelete(NULL);
}

/**
 * @brief The notes' worker (core 0): the microphones read 10 ms at a time into the note analysis (A2 to C8),
 *        and each NT_HOP samples the notes' levels into the ring (each note over its columns) with the notes
 *        sounding.
 * @param[in] arg  unused
 */
static void notes_worker(void *arg)
{
    notes_t *nt = heap_caps_malloc(sizeof(notes_t), MALLOC_CAP_SPIRAM);   /* (PSRAM, cached: see worker()) */
    int16_t *raw = heap_caps_malloc(NT_READ * 2 * sizeof(int16_t), MALLOC_CAP_SPIRAM);
    float *x = heap_caps_malloc(NT_READ * sizeof(float), MALLOC_CAP_SPIRAM);
    float *db = heap_caps_malloc(NOTE_COUNT * sizeof(float), MALLOC_CAP_SPIRAM);
    if (!nt || !raw || !x || !db) {
        s_mic_err = ESP_ERR_NO_MEM;
        s_run = false;
    } else {
        notes_init(nt, (float)bsp_audio_sample_rate(), NOTE_LO, NOTE_HI);
    }
    if (s_settle) {
        vTaskDelay(pdMS_TO_TICKS(SETTLE_MS));      /* (else Gibberlink's worker stops the mics just after) */
    }
    bool mic = false;
    int since = 0;                                  /* samples since the last levels */
    while (s_run) {
        if (!mic) {
            esp_err_t err = bsp_mic_start();
            if (err != ESP_OK) {
                s_mic_err = err;
                vTaskDelay(pdMS_TO_TICKS(500));
                continue;
            }
            s_mic_err = 0;
            mic = true;
        }
        size_t got = 0;
        esp_err_t err = bsp_mic_read(raw, NT_READ, &got, 100);
        if (err == ESP_ERR_INVALID_STATE) {
            mic = false;                            /* (stopped under us) */
            continue;
        }
        if ((err != ESP_OK && err != ESP_ERR_TIMEOUT) || !got) {
            continue;
        }
        for (size_t i = 0; i < got; i++) {
            x[i] = 0.5f * (float)(raw[2 * i] + raw[2 * i + 1]);   /* MIC1 and MIC2 */
        }
        notes_push(nt, x, (int)got);
        since += (int)got;
        if (since < NT_HOP) {
            continue;
        }
        since -= NT_HOP;                            /* (the rest counts towards the next) */
        notes_levels(nt, db);
        uint8_t *row = s_ring + (s_wr % RING) * PLOT_W;
        for (int n = NOTE_LO; n <= NOTE_HI; n++) {
            uint8_t lv = spec_level(db[n], DB_FLOOR, DB_TOP);
            for (int c = note_col(n); c < note_col(n + 1); c++) {
                row[c] = lv;
            }
        }
        int sounding[NT_SHOWN];
        int k = notes_peaks(db, NT_FLOOR, NT_WITHIN, NT_RISE, sounding, NT_SHOWN);
        portENTER_CRITICAL(&s_mux);
        memcpy(s_sounding, sounding, sizeof(int) * (size_t)k);
        s_sounding_n = k;
        s_wr = s_wr + 1;
        portEXIT_CRITICAL(&s_mux);
        vTaskDelay(1);                              /* (core 0's idle task runs: the watchdog; ~2.5 ms of sums a hop) */
    }
    if (mic) {
        bsp_mic_stop();
    }
    heap_caps_free(nt);
    heap_caps_free(raw);
    heap_caps_free(x);
    heap_caps_free(db);
    s_task = NULL;
    xSemaphoreGive(s_done);
    vTaskDelete(NULL);
}

/**
 * @brief Starts the worker (Gibberlink paused first: the two can't share the microphones).
 */
static void start(void)
{
    if (s_task) {
        return;
    }
    if (!s_done) {
        s_done = xSemaphoreCreateBinary();
    }
    if (!s_ring) {
        s_ring = heap_caps_calloc(RING, PLOT_W, MALLOC_CAP_SPIRAM);
    }
    if (!s_done || !s_ring) {
        s_mic_err = ESP_ERR_NO_MEM;
        return;
    }
    s_settle = is_gibberlink_enabled();
    if (s_settle) {
        gibberlink_set_enabled(false);
        s_is_gibber_paused = true;
        sudoku_ui_notice("Gibberlink is paused while the analyzer listens.", 3000);
    }
    xSemaphoreTake(s_done, 0);                     /* (an old give) */
    s_run = true;
    s_mic_err = 0;
    s_rd = s_wr;
    s_sounding_n = 0;
    if (xTaskCreatePinnedToCore(s_is_notes ? notes_worker : worker, "spectrum", 4096, NULL, 2, &s_task, 0) != pdPASS) {
        s_run = false;
        s_task = NULL;
        s_mic_err = ESP_ERR_NO_MEM;
    }
}

/**
 * @brief Stops the worker and waits for it to let the microphones go, then Gibberlink back on if it was.
 */
static void stop(void)
{
    if (s_task) {
        s_run = false;
        xSemaphoreTake(s_done, pdMS_TO_TICKS(STOP_WAIT_MS));
    }
    if (s_is_gibber_paused) {
        s_is_gibber_paused = false;
        gibberlink_set_enabled(is_store_gibberlink());
    }
}

/* ================================================================ the picture */

/**
 * @brief Flushes picture rows from the CPU's cache (for the PPA's DMA).
 * @param[in] y0  the first row
 * @param[in] y1  the last
 */
static void flush_rows(int y0, int y1)
{
    if (y1 < y0) {
        return;
    }
    esp_cache_msync(s_buf + (size_t)y0 * PLOT_W, (size_t)(y1 - y0 + 1) * PLOT_W * 2, ESP_CACHE_MSYNC_FLAG_DIR_C2M);
}

/**
 * @brief Points the two images at the ring (the waterfall from s_top; the bars: the whole picture in the first).
 */
static void show_ring(void)
{
    int top = s_is_waterfall ? s_top : 0;
    for (int k = 0; k < 2; k++) {
        int y0 = k ? 0 : top, h = k ? top : PLOT_H - top;
        if (!s_img[k]) {
            continue;
        }
        lv_obj_set_hidden(s_img[k], h == 0);
        if (h == 0) {
            continue;
        }
        s_dsc[k].header.h = (uint32_t)h;
        s_dsc[k].data = (const uint8_t *)(s_buf + (size_t)y0 * PLOT_W);
        s_dsc[k].data_size = (uint32_t)h * PLOT_W * 2;
        lv_image_set_src(s_img[k], &s_dsc[k]);     /* (no image cache in lv_conf.h: the new view is read as is) */
        lv_obj_set_pos(s_img[k], 0, k ? PLOT_H - top : 0);
    }
}

/**
 * @brief A pixel of the bars' background: the grid or plain.
 * @param[in] x  column
 * @param[in] y  row, from the top
 * @return its colour
 */
static uint16_t bg_px(int x, int y)
{
    return s_t->gx[x] || s_t->gy[y] ? s_grid : s_bg;
}

/**
 * @brief The grid for a sample rate: a line at each frequency mark, and each 20 dB; the marks' labels placed.
 * @param[in] rate  Hz
 */
static void make_grid(uint32_t rate)
{
    static const char *const MARK_TEXT[MARKS] = {"50", "100", "200", "500", "1k", "2k", "5k", "10 kHz"};
    memset(s_t->gx, 0, sizeof(s_t->gx));
    memset(s_t->gy, 0, sizeof(s_t->gy));
    for (int i = 0; i < AXIS_LABELS; i++) {
        lv_obj_t *l = s_axis ? lv_obj_get_child(s_axis, i) : NULL;
        float c;                                    /* the mark's column */
        bool on;
        if (s_is_notes) {                           /* C3 .. C8: a line at each C's left, the label on the key */
            on = i < NOTE_MARKS;
            int n = 48 + 12 * i;
            if (on) {
                s_t->gx[note_col(n)] = 1;
            }
            c = 0.5f * (float)(note_col(n) + note_col(n + 1));
            if (l) {
                lv_label_set_text_fmt(l, "C%d", 3 + i);
            }
        } else {
            c = i < MARKS ? spec_hz_col((float)MARK_HZ[i], PLOT_W, F_LO, f_hi(rate)) : -1.0f;
            on = c >= 0.0f && c <= (float)(PLOT_W - 1);
            if (on) {
                s_t->gx[(int)lroundf(c)] = 1;
            }
            if (l && i < MARKS) {
                lv_label_set_text(l, MARK_TEXT[i]);
            }
        }
        if (l) {
            lv_obj_set_hidden(l, !on);
            lv_obj_update_layout(l);
            lv_obj_set_pos(l, PLOT_X + (int)lroundf(c) - lv_obj_get_width(l) / 2, 0);
        }
    }
    for (int k = 1; k < 4; k++) {                  /* -40, -60, -80 dB */
        s_t->gy[k * PLOT_H / 4] = 1;
    }
    s_drawn_rate = rate;
}

/**
 * @brief The piano keys' strip: each note's key (white or black, as on a keyboard; a thin line between two
 *        white ones), lit in orange while it sounds; redrawn only when the lit keys changed.
 * @param[in] lit  NOTE_COUNT flags
 * @param[in] force  redraw anyway
 * @return true if they changed (or were redrawn)
 */
static bool keys_draw(const uint8_t *lit, bool force)
{
    if (!s_keys_buf || (!force && memcmp(lit, s_lit, NOTE_COUNT) == 0)) {
        return false;
    }
    memcpy(s_lit, lit, NOTE_COUNT);
    static const uint16_t IS_BLACK = 1 << 1 | 1 << 3 | 1 << 6 | 1 << 8 | 1 << 10;   /* C# D# F# G# A# */
    const uint16_t white = c565(0xE6E8EC), black = c565(0x2A2E36), edge = c565(0x8A8F99), on = c565(0xF4801F);
    for (int n = NOTE_LO; n <= NOTE_HI; n++) {
        bool is_black = IS_BLACK >> (n % 12) & 1;
        bool is_white_pair = !is_black && n > 0 && !(IS_BLACK >> ((n - 1) % 12) & 1);   /* (E-F, B-C) */
        uint16_t c = lit[n] ? on : is_black ? black : white;
        for (int x = note_col(n); x < note_col(n + 1); x++) {
            uint16_t px = x == note_col(n) && is_white_pair ? edge : c;
            for (int y = 0; y < KEYS_H; y++) {
                s_keys_buf[y * PLOT_W + x] = px;
            }
        }
    }
    esp_cache_msync(s_keys_buf, (size_t)PLOT_W * KEYS_H * 2, ESP_CACHE_MSYNC_FLAG_DIR_C2M);
    if (s_keys) {
        lv_obj_invalidate(s_keys);
    }
    return true;
}

/**
 * @brief The screen laid out for its kind: the title, the keys' strip (by note) and the marks under it.
 */
static void kind_layout(void)
{
    if (s_title) {
        lv_label_set_text(s_title, s_is_notes ? "Note spectrum" : "Spectrum analyzer");
    }
    if (s_keys) {
        lv_obj_set_hidden(s_keys, !s_is_notes);
        static const uint8_t NONE[NOTE_COUNT] = {0};
        keys_draw(NONE, true);
    }
    if (s_axis) {
        lv_obj_set_y(s_axis, PLOT_Y + PLOT_H + (s_is_notes ? KEYS_H + 6 : 4));
    }
}

/**
 * @brief The whole picture again for the view: the bars' empty grid, or a black waterfall.
 */
static void repaint(void)
{
    for (int y = 0; y < PLOT_H; y++) {
        uint16_t *row = s_buf + (size_t)y * PLOT_W;
        for (int x = 0; x < PLOT_W; x++) {
            row[x] = s_is_waterfall ? s_t->heat[0] : bg_px(x, y);
        }
    }
    memset(s_t->bar, 0, sizeof(s_t->bar));
    memset(s_t->pk, 0, sizeof(s_t->pk));
    memset(s_t->hold, 0, sizeof(s_t->hold));
    s_top = 0;
    flush_rows(0, PLOT_H - 1);
    for (int k = 0; k < 4; k++) {
        if (s_db_lbl[k]) {
            lv_obj_set_hidden(s_db_lbl[k], s_is_waterfall);
        }
    }
    if (s_hint_lbl) {
        lv_label_set_text(s_hint_lbl, s_is_waterfall ? "Tap the graph for bars" : "Tap the graph for the waterfall");
    }
    show_ring();
    if (s_plot) {
        lv_obj_invalidate(s_plot);
    }
}

/**
 * @brief A bars' pixel by the column's new bar and mark.
 * @param[in] x  column
 * @param[in] h  height from the bottom, px
 * @param[in] bar  the bar's height
 * @param[in] pk  the mark's
 * @return its colour
 */
static uint16_t bar_px(int x, int h, int bar, int pk)
{
    if (pk > bar && h >= pk && h < pk + PEAK_PX) {
        return s_mark;
    }
    return h < bar ? s_t->grad[h] : bg_px(x, PLOT_H - 1 - h);
}

/**
 * @brief Repaints a column's pixels from h0 up to (not including) h1 (in any order; clipped).
 * @param[in] x  column
 * @param[in] h0  one end
 * @param[in] h1  the other
 * @param[in] bar  the new bar
 * @param[in] pk  the new mark
 * @param[in,out] lo  the lowest row painted (from the top), widened
 * @param[in,out] hi  the highest
 */
static void paint_span(int x, int h0, int h1, int bar, int pk, int *lo, int *hi)
{
    if (h0 > h1) {
        int t = h0;
        h0 = h1;
        h1 = t;
    }
    h0 = h0 < 0 ? 0 : h0;
    h1 = h1 > PLOT_H ? PLOT_H : h1;
    for (int h = h0; h < h1; h++) {
        s_buf[(size_t)(PLOT_H - 1 - h) * PLOT_W + x] = bar_px(x, h, bar, pk);
    }
    if (h1 > h0) {
        *lo = LV_MIN(*lo, PLOT_H - h1);
        *hi = LV_MAX(*hi, PLOT_H - 1 - h0);
    }
}

/**
 * @brief The bars brought to a spectrum: each bar up at once or falling back, its mark held then falling;
 *        only the pixels that change are painted, then flushed and redrawn.
 * @param[in] lv  PLOT_W levels, 0..255
 */
static void bars_step(const uint8_t *lv)
{
    int lo = PLOT_H, hi = -1;
    for (int x = 0; x < PLOT_W; x++) {
        int t = lv[x] * PLOT_H / 256;
        int b0 = s_t->bar[x], p0 = s_t->pk[x];
        int b1 = t > b0 - FALL_PX ? t : b0 - FALL_PX;
        b1 = b1 < 0 ? 0 : b1;
        int p1 = p0;
        if (b1 >= p0) {
            p1 = b1;
            s_t->hold[x] = PEAK_HOLD;
        } else if (s_t->hold[x]) {
            s_t->hold[x]--;
        } else {
            p1 = p0 - PEAK_FALL > b1 ? p0 - PEAK_FALL : b1;
        }
        if (b1 == b0 && p1 == p0) {
            continue;
        }
        paint_span(x, b0, b1, b1, p1, &lo, &hi);
        paint_span(x, p0, p0 + PEAK_PX, b1, p1, &lo, &hi);
        paint_span(x, p1, p1 + PEAK_PX, b1, p1, &lo, &hi);
        s_t->bar[x] = (int16_t)b1;
        s_t->pk[x] = (int16_t)p1;
    }
    if (hi >= lo) {
        flush_rows(lo, hi);
        lv_area_t a;
        lv_obj_get_coords(s_img[0], &a);
        a.y2 = a.y1 + hi;
        a.y1 = a.y1 + lo;
        lv_obj_invalidate_area(s_img[0], &a);
    }
}

/**
 * @brief A spectrum into the waterfall: a new row above the top one (the ring's), flushed.
 * @param[in] lv  PLOT_W levels, 0..255
 */
static void waterfall_row(const uint8_t *lv)
{
    s_top = (s_top + PLOT_H - 1) % PLOT_H;
    uint16_t *row = s_buf + (size_t)s_top * PLOT_W;
    for (int x = 0; x < PLOT_W; x++) {
        row[x] = s_t->heat[lv[x]];
    }
    flush_rows(s_top, s_top);
}

/**
 * @brief Writes the loudest frequency, or why nothing is heard.
 */
static void peak_text(void)
{
    if (s_mic_err) {
        lv_label_set_text_fmt(s_peak_lbl, "The microphones didn't start (%s)", esp_err_to_name(s_mic_err));
        lv_obj_set_style_text_color(s_peak_lbl, C_ORANGE, 0);
        return;
    }
    lv_obj_set_style_text_color(s_peak_lbl, C_TEXT, 0);
    if (s_is_notes) {                               /* the notes sounding, low to high */
        int notes[NT_SHOWN], k;
        portENTER_CRITICAL(&s_mux);
        k = s_sounding_n;
        memcpy(notes, s_sounding, sizeof(int) * (size_t)k);
        portEXIT_CRITICAL(&s_mux);
        char text[NT_SHOWN * 6 + 8] = "", nm[8];
        for (int i = 0; i < k; i++) {
            note_name(notes[i], nm);
            strcat(text, i ? "  " : "");
            strcat(text, nm);
        }
        lv_label_set_text(s_peak_lbl, k ? text : "Quiet");
        return;
    }
    portENTER_CRITICAL(&s_mux);
    float hz = s_peak_hz, db = s_peak_db;
    portEXIT_CRITICAL(&s_mux);
    if (db < DB_FLOOR + 10.0f) {
        lv_label_set_text(s_peak_lbl, "Quiet");
    } else if (hz >= 1000.0f) {
        int c = (int)lroundf(hz / 10.0f);           /* (LVGL's printf has no %f: hundredths of a kHz by hand) */
        lv_label_set_text_fmt(s_peak_lbl, "Peak  %d.%02d kHz   %d dB", c / 100, c % 100, (int)lroundf(db));
    } else {
        lv_label_set_text_fmt(s_peak_lbl, "Peak  %d Hz   %d dB", (int)lroundf(hz), (int)lroundf(db));
    }
}

/**
 * @brief The screen's timer: what the worker made since the last tick into the picture.
 * @param[in] t  the timer
 */
static void tick(lv_timer_t *t)
{
    if (!s_plot || is_saver_shown()) {           /* (no graph: no memory for it) */
        return;
    }
    uint32_t rate = s_rate;
    if (!s_is_notes && rate && rate != s_drawn_rate) {   /* (the speaker's rate changed: the axis with it) */
        make_grid(rate);
        repaint();
    }
    portENTER_CRITICAL(&s_mux);
    uint32_t wr = s_wr;
    portEXIT_CRITICAL(&s_mux);
    if (wr - s_rd > RING - 2) {                    /* (fallen behind: the newest only) */
        s_rd = wr - (RING - 2);
    }
    if (wr != s_rd) {
        if (s_is_waterfall) {
            for (; s_rd != wr; s_rd++) {
                waterfall_row(s_ring + (s_rd % RING) * PLOT_W);
            }
            show_ring();
        } else {
            bars_step(s_ring + ((wr - 1) % RING) * PLOT_W);
            s_rd = wr;
        }
    }
    if (s_is_notes) {                               /* the keys follow at once */
        uint8_t lit[NOTE_COUNT] = {0};
        portENTER_CRITICAL(&s_mux);
        for (int i = 0; i < s_sounding_n; i++) {
            lit[s_sounding[i]] = 1;
        }
        portEXIT_CRITICAL(&s_mux);
        if (keys_draw(lit, false)) {
            s_peak_tick = 6;                        /* (the names with the keys, at once) */
        }
    }
    if (++s_peak_tick >= 6) {                      /* (about 5 a second: readable) */
        s_peak_tick = 0;
        peak_text();
    }
}

/**
 * @brief A tap on the graph: the other view.
 * @param[in] e  the event
 */
static void plot_cb(lv_event_t *e)
{
    s_is_waterfall = !s_is_waterfall;
    repaint();
}

/* (documented in ui_spectrum.h) */
void spectrum_ui_create(lv_obj_t *scr, lv_event_cb_t back_cb)
{
    if (s_timer) {                                 /* rebuilt on a theme change */
        lv_timer_delete(s_timer);
        s_timer = NULL;
    }
    s_img[0] = s_img[1] = NULL;
    s_plot = NULL;
    make_btn(scr, 12, 10, 120, 52, LV_SYMBOL_LEFT "  Back", &lv_font_montserrat_18, back_cb, NULL);
    s_title = make_label(scr, &lv_font_montserrat_28, C_TEXT);
    lv_obj_set_pos(s_title, 150, 20);
    s_keys = NULL;

    if (!s_buf) {
        s_buf = heap_caps_aligned_alloc(64, (size_t)PLOT_W * PLOT_H * 2, MALLOC_CAP_SPIRAM);
    }
    if (!s_t) {
        s_t = heap_caps_calloc(1, sizeof(tables_t), MALLOC_CAP_SPIRAM);
    }
    if (!s_keys_buf) {
        s_keys_buf = heap_caps_aligned_alloc(64, (size_t)PLOT_W * KEYS_H * 2, MALLOC_CAP_SPIRAM);
    }
    if (!s_buf || !s_t || !s_keys_buf) {
        lv_label_set_text(s_title, s_is_notes ? "Note spectrum" : "Spectrum analyzer");
        lv_obj_t *m = make_wrap_text(scr, &lv_font_montserrat_18, C_ORANGE, "No memory for the graph.");
        lv_obj_set_pos(m, 24, 100);
        return;
    }
    s_bg = c565(0x0B0E14);                          /* (an instrument's dark face, in either look) */
    s_grid = c565(0x262C38);
    s_mark = c565(0xF2F4F8);
    for (int u = 0; u < 256; u++) {
        s_t->heat[u] = c565(spec_heat((uint8_t)u));
    }
    for (int h = 0; h < PLOT_H; h++) {             /* the bars: blue at the bottom, through to yellow at the top */
        s_t->grad[h] = c565(spec_heat((uint8_t)(70 + h * 175 / PLOT_H)));
    }

    s_plot = lv_obj_create(scr);
    lv_obj_remove_style_all(s_plot);
    lv_obj_set_size(s_plot, PLOT_W, PLOT_H);
    lv_obj_set_pos(s_plot, PLOT_X, PLOT_Y);
    lv_obj_set_scrollable(s_plot, false);
    lv_obj_set_clickable(s_plot, true);
    lv_obj_add_event_cb(s_plot, plot_cb, LV_EVENT_CLICKED, NULL);
    for (int k = 0; k < 2; k++) {
        memset(&s_dsc[k], 0, sizeof(s_dsc[k]));
        s_dsc[k].header.magic = LV_IMAGE_HEADER_MAGIC;
        s_dsc[k].header.cf = LV_COLOR_FORMAT_RGB565;
        s_dsc[k].header.w = PLOT_W;
        s_dsc[k].header.h = PLOT_H;
        s_dsc[k].header.stride = PLOT_W * 2;
        s_dsc[k].data = (const uint8_t *)s_buf;
        s_dsc[k].data_size = (uint32_t)PLOT_W * PLOT_H * 2;
        s_img[k] = lv_image_create(s_plot);
        lv_obj_set_clickable(s_img[k], false);
        lv_image_set_src(s_img[k], &s_dsc[k]);
    }
    static const char *const DB_TEXT[4] = {"-20 dB", "-40", "-60", "-80"};
    for (int k = 0; k < 4; k++) {                  /* on the grid's lines, at the left */
        s_db_lbl[k] = make_label(s_plot, &lv_font_montserrat_14, lv_color_hex(0x8A93A6));
        lv_label_set_text(s_db_lbl[k], DB_TEXT[k]);
        lv_obj_set_pos(s_db_lbl[k], 6, k * PLOT_H / 4 + 3);
    }

    s_axis = lv_obj_create(scr);                    /* the frequency marks under the graph */
    lv_obj_remove_style_all(s_axis);
    lv_obj_set_size(s_axis, SCR_W, 22);
    lv_obj_set_pos(s_axis, 0, PLOT_Y + PLOT_H + 4);
    lv_obj_set_clickable(s_axis, false);
    for (int i = 0; i < AXIS_LABELS; i++) {         /* (their texts and places: make_grid()) */
        make_label(s_axis, &lv_font_montserrat_14, C_MUTED);
    }
    memset(&s_keys_dsc, 0, sizeof(s_keys_dsc));     /* the piano keys, between the graph and the marks */
    s_keys_dsc.header.magic = LV_IMAGE_HEADER_MAGIC;
    s_keys_dsc.header.cf = LV_COLOR_FORMAT_RGB565;
    s_keys_dsc.header.w = PLOT_W;
    s_keys_dsc.header.h = KEYS_H;
    s_keys_dsc.header.stride = PLOT_W * 2;
    s_keys_dsc.data = (const uint8_t *)s_keys_buf;
    s_keys_dsc.data_size = (uint32_t)PLOT_W * KEYS_H * 2;
    s_keys = lv_image_create(scr);
    lv_obj_set_clickable(s_keys, false);
    lv_image_set_src(s_keys, &s_keys_dsc);
    lv_obj_set_pos(s_keys, PLOT_X, PLOT_Y + PLOT_H + 2);

    s_peak_lbl = make_label(scr, &lv_font_montserrat_20, C_TEXT);
    lv_label_set_text(s_peak_lbl, "Listening ...");
    lv_obj_set_pos(s_peak_lbl, 16, PLOT_Y + PLOT_H + 40);
    s_hint_lbl = make_label(scr, &lv_font_montserrat_16, C_MUTED);
    lv_obj_align(s_hint_lbl, LV_ALIGN_TOP_RIGHT, -16, PLOT_Y + PLOT_H + 43);

    kind_layout();
    uint32_t rate = s_rate ? s_rate : bsp_audio_sample_rate();
    make_grid(rate ? rate : 24000);
    repaint();
    s_timer = lv_timer_create(tick, TICK_MS, NULL);
    if (!s_is_shown) {
        lv_timer_pause(s_timer);
    }
}

/* (documented in ui_spectrum.h) */
void spectrum_ui_set_shown(bool shown)
{
    s_is_shown = shown;
    if (shown) {
        if (s_plot) {
            repaint();                             /* (a fresh start: nothing old in the waterfall) */
        }
        start();
        s_peak_tick = 0;
        if (s_timer) {
            lv_timer_resume(s_timer);
        }
    } else {
        if (s_timer) {
            lv_timer_pause(s_timer);
        }
        stop();
    }
}

/* (documented in ui_spectrum.h) */
void spectrum_ui_set_notes(bool notes)
{
    if (s_is_shown || s_task) {
        return;                                    /* (only between visits: the worker reads it) */
    }
    s_is_notes = notes;
    if (s_plot) {
        kind_layout();
        make_grid(s_drawn_rate ? s_drawn_rate : 24000);
    }
}

/* (documented in ui_spectrum.h) */
bool is_spectrum_notes(void)
{
    return s_is_notes;
}

/* (documented in ui_spectrum.h) */
bool is_spectrum_waterfall(void)
{
    return s_is_waterfall;
}
