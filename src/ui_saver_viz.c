/**
 * @file ui_saver_viz.c
 * @ingroup ui_sudoku
 * @brief The music visualizer screen saver: what the microphones hear, as a warping feedback picture in
 *        3Blue1Brown's colours (saver_viz_core.c), the looks changing every 20 seconds.
 *
 * A task on the worker core reads the microphones (MIC1 and MIC2 averaged) 10 ms at a time into a ring; the
 * painter (saver_painter_start(), also on the worker core) takes the latest VIZ_FFT samples for each picture
 * (the PPA scales it up into the screen's: 18 to 19 pictures a second, as fast as LVGL puts them on the panel),
 * so what's drawn is the sound of the moment however fast the pictures come. Gibberlink, which listens to the
 * same microphones, pauses while it shows; so does Tools' Spectrum analyzer if it was open under it.
 */
#include "ui_internal.h"
#include "saver_viz_core.h"
#include "gibberlink.h"
#include "esp_heap_caps.h"
#include "esp_timer.h"
#include "driver/ppa.h"

#define VZ_RING         4096                    /**< the ring of samples (mono), a power of 2 */
#define VZ_READ         240                     /**< frames read at a time (10 ms at 24 kHz) */
#define VZ_SETTLE_MS    300                     /**< Gibberlink just paused: its worker lets the mics go in this */

/** @brief The colours cycled through (3Blue1Brown's). */
static const uint32_t VZ_COLOURS[VIZ_COLOURS] = {SV_BLUE, SV_TEAL, SV_GREEN, SV_YELLOW_E, SV_GOLD, SV_RED, SV_PINK};

static int16_t *vz_ring;                  /**< the latest samples (PSRAM) */
static int16_t *vz_pcm;                   /**< the painter's copy of the latest VIZ_FFT (PSRAM) */
static int16_t *vz_raw;                   /**< the microphones' frames as read (PSRAM) */
static volatile uint32_t vz_wr;           /**< samples written to the ring */
static TaskHandle_t vz_task;              /**< the microphones' task (NULL: none) */
static volatile bool vz_quit;             /**< it should stop */
static volatile bool vz_gone;             /**< it has stopped (the mics let go) */
static bool vz_settle;                    /**< it waits VZ_SETTLE_MS first */
static bool is_vz_gibber_paused;          /**< Gibberlink paused for the saver */
static bool is_vz_spectrum_paused;        /**< the Spectrum analyzer's listening paused for it */
static int64_t vz_last_us;                /**< the last picture's time */
static ppa_client_handle_t vz_ppa;        /**< the picture scaled into the screen's by the PPA (NULL: the CPU) */
static bool is_vz_on;                     /**< started (saver_viz_stop() does nothing otherwise) */

/**
 * @brief The microphones' task: 10 ms at a time into the ring; started again if stopped under it.
 * @param[in] arg  unused
 */
static void viz_mic_task(void *arg)
{
    (void)arg;
    if (vz_settle) {
        vTaskDelay(pdMS_TO_TICKS(VZ_SETTLE_MS));
    }
    bool mic = false;
    while (!vz_quit) {
        if (!mic) {
            if (bsp_mic_start() != ESP_OK) {
                vTaskDelay(pdMS_TO_TICKS(500));
                continue;
            }
            mic = true;
        }
        size_t got = 0;
        esp_err_t err = bsp_mic_read(vz_raw, VZ_READ, &got, 100);
        if (err == ESP_ERR_INVALID_STATE) {
            mic = false;                            /* (stopped under us) */
            continue;
        }
        uint32_t wr = vz_wr;
        for (size_t i = 0; i < got; i++) {
            vz_ring[(wr + i) & (VZ_RING - 1)] = (int16_t)((vz_raw[2 * i] + vz_raw[2 * i + 1]) / 2);
        }
        vz_wr = wr + (uint32_t)got;
        vTaskDelay(1);                              /* (a tick at least: the idle task, the watchdog) */
    }
    if (mic) {
        bsp_mic_stop();
    }
    vz_gone = true;
    vTaskDelete(NULL);
}

/**
 * @brief The picture scaled up VIZ_SCALE times and made RGB565 by the PPA (it syncs the caches itself).
 * @param[out] px  the screen's picture (cache-line aligned)
 * @return false if it couldn't (viz_frame() does it then)
 */
static bool viz_scale_up(uint16_t *px)
{
    if (!vz_ppa) {
        return false;
    }
    ppa_srm_oper_config_t o = {
        .in = {
            .buffer = viz_picture(), .pic_w = VIZ_W, .pic_h = VIZ_W, .block_w = VIZ_W, .block_h = VIZ_W,
            .srm_cm = PPA_SRM_COLOR_MODE_ARGB8888
        },
        .out = {
            .buffer = px, .buffer_size = SCR_W * SCR_W * sizeof(uint16_t), .pic_w = SCR_W, .pic_h = SCR_W,
            .srm_cm = PPA_SRM_COLOR_MODE_RGB565
        },
        .rotation_angle = PPA_SRM_ROTATION_ANGLE_0,
        .scale_x = (float)SCR_W / VIZ_W,
        .scale_y = (float)SCR_W / VIZ_W,
        .mode = PPA_TRANS_MODE_BLOCKING,
    };
    if (ppa_do_scale_rotate_mirror(vz_ppa, &o) != ESP_OK) {
        ppa_unregister_client(vz_ppa);              /* (the CPU from now on) */
        vz_ppa = NULL;
        return false;
    }
    return true;
}

/**
 * @brief A picture (in the painter's task): the latest sound, the picture moved on by the time gone by, scaled up.
 * @param[out] px  the picture to paint
 * @return true (always something new: the picture moves in silence too)
 */
static bool viz_paint(uint16_t *px)
{
    const int64_t now = esp_timer_get_time();
    const uint32_t ms = vz_last_us ? (uint32_t)((now - vz_last_us) / 1000) : 40;
    vz_last_us = now;
    const uint32_t wr = vz_wr;
    for (int i = 0; i < VIZ_FFT; i++) {
        vz_pcm[i] = vz_ring[(wr - VIZ_FFT + i) & (VZ_RING - 1)];
    }
    viz_sound(vz_pcm, (float)bsp_audio_sample_rate(), ms);
    viz_step(ms);
    if (!viz_scale_up(px)) {
        viz_frame(px);
    }
    return true;
}

/* (documented in ui_internal.h) */
bool saver_viz_start(lv_obj_t *parent)
{
    is_vz_on = true;
    vz_last_us = 0;
    vz_wr = 0;
    vz_ring = heap_caps_calloc(VZ_RING, sizeof(int16_t), MALLOC_CAP_SPIRAM);
    vz_pcm = heap_caps_malloc(VIZ_FFT * sizeof(int16_t), MALLOC_CAP_SPIRAM);
    vz_raw = heap_caps_malloc(VZ_READ * 2 * sizeof(int16_t), MALLOC_CAP_SPIRAM);
    ppa_client_config_t pc = {.oper_type = PPA_OPERATION_SRM, .max_pending_trans_num = 1};
    if (ppa_register_client(&pc, &vz_ppa) != ESP_OK) {
        vz_ppa = NULL;
    }
    if (!vz_ring || !vz_pcm || !vz_raw || !viz_start(esp_random(), VZ_COLOURS) || !saver_pic_start(parent) ||
            !saver_painter_start(viz_paint, WORKER_CORE, "viz", 6144)) {
        saver_viz_stop();
        return false;
    }
    if (lv_screen_active() == screen_spectrum()) { /* (it listens too: one at a time) */
        spectrum_ui_set_shown(false);
        is_vz_spectrum_paused = true;
    }
    vz_settle = is_gibberlink_enabled();
    if (vz_settle) {
        gibberlink_set_enabled(false);
        is_vz_gibber_paused = true;
    }
    vz_quit = vz_gone = false;
    if (xTaskCreatePinnedToCore(viz_mic_task, "viz_mic", 3072, NULL, 2, &vz_task, WORKER_CORE) != pdPASS) {
        vz_task = NULL;
        saver_viz_stop();
        return false;
    }
    return true;
}

/* (documented in ui_internal.h) */
void saver_viz_stop(void)
{
    if (!is_vz_on) {                                /* (another saver's picture isn't ours to stop) */
        return;
    }
    is_vz_on = false;
    saver_painter_stop();                           /* (its task first: it paints the second picture) */
    if (vz_task) {                                  /* the microphones let go, before anyone else takes them */
        vz_quit = true;
        while (!vz_gone) {
            vTaskDelay(1);
        }
        vz_task = NULL;
    }
    if (is_vz_gibber_paused) {
        is_vz_gibber_paused = false;
        gibberlink_set_enabled(is_store_gibberlink());
    }
    if (is_vz_spectrum_paused) {
        is_vz_spectrum_paused = false;
        if (lv_screen_active() == screen_spectrum()) {
            spectrum_ui_set_shown(true);
        }
    }
    saver_pic_stop();                               /* (its image goes before its memory; both pictures) */
    if (vz_ppa) {
        ppa_unregister_client(vz_ppa);
        vz_ppa = NULL;
    }
    viz_free();
    heap_caps_free(vz_ring);
    heap_caps_free(vz_pcm);
    heap_caps_free(vz_raw);
    vz_ring = vz_pcm = vz_raw = NULL;
}
