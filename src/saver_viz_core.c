/**
 * @file saver_viz_core.c
 * @ingroup saver_viz_core
 * @brief The music visualizer: the sound's waveform, spectrum and beats, and the feedback picture (warped,
 *        dimmed, the sound drawn over it). See saver_viz_core.h.
 */
#ifdef ESP_PLATFORM
#pragma GCC optimize("O2")                  /* (the warp: a third faster than the build's -Os) */
#endif
#include "saver_viz_core.h"
#include "spectrum_core.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

#define VZ_PI           3.14159265f
#define VZ_CELL         (VIZ_W / VIZ_MESH)  /**< a mesh cell's side, px */
#define VZ_NODES        (VIZ_MESH + 1)      /**< the mesh's corners a side */
#define VZ_FRAME_MS     40.0f               /**< the looks' numbers are per frame of this */
#define VZ_PHASE_LAG    12                  /**< the phase portrait: each point against the one this many later */
#define VZ_BEAT_GAP_MS  280                 /**< beats at least this far apart, ms */
#define VZ_BEAT_RATIO   2.0f                /**< a beat: the bass's power this many times its recent average */
#define VZ_BEAT_MIN     1e-6f               /**< and at least this (-60 dBFS): silence has none */
#define VZ_KICK_MS      180.0f              /**< a beat's kick dies away over about this, ms */

/** @brief What a look draws. */
enum { SH_RING, SH_SPOKES, SH_LINE, SH_PHASE };

/** @brief A look: its warp (per 40 ms frame) and what it draws. */
typedef struct {
    float zoom;                             /**< over 1: the picture grows from the middle (a tunnel); under: shrinks */
    float rot;                              /**< turns, radians */
    float swirl;                            /**< more turn at the middle, radians (a whirlpool) */
    float wobble;                           /**< ripples across, px */
    float rise;                             /**< moves up, px */
    float decay;                            /**< what's left of the picture's brightness */
    int shape;                              /**< SH_* */
} look_t;

/** @brief The looks: a tunnel, a whirlpool, smoke, a flower. */
static const look_t LOOKS[VIZ_PRESETS] = {
    {1.030f, 0.010f, 0.000f, 0.0f, 0.0f, 0.955f, SH_RING},      /* a tunnel: the waveform's rings streaming out */
    {0.985f, -0.015f, 0.050f, 0.0f, 0.0f, 0.965f, SH_SPOKES},   /* a whirlpool: the spectrum's spokes swirling in */
    {1.000f, 0.000f, 0.000f, 1.4f, 2.0f, 0.960f, SH_LINE},      /* smoke: the waveform rising, rippled */
    {1.012f, 0.025f, -0.035f, 0.4f, 0.0f, 0.950f, SH_PHASE},    /* a flower: a phase portrait, four times, turning */
};

/** @brief The memory viz_start() takes. */
typedef struct {
    uint32_t *pic[2];                       /**< the picture twice, 0xRRGGBB (the warp reads one, writes the other) */
    int32_t mu[VZ_NODES * VZ_NODES];        /**< the mesh's corners: where each reads from, x (16.16) */
    int32_t mv[VZ_NODES * VZ_NODES];        /**< and y */
    spec_t sp;                              /**< the FFT */
    float db[SPEC_BINS];                    /**< its levels */
} viz_mem_t;

static viz_mem_t *vz;                       /**< (NULL: not started) */
static int vz_cur;                          /**< the picture showing: vz->pic[vz_cur] */
static uint32_t vz_rng;                     /**< the random state (xorshift) */
static uint32_t vz_colours[VIZ_COLOURS];    /**< the colours cycled through */
static float vz_wave[VIZ_WAVE];             /**< the waveform, -1..1 */
static float vz_band[VIZ_BANDS];            /**< the spectrum, 0..1 */
static float vz_env;                        /**< the waveform's scale: the loudest lately */
static float vz_loud;                       /**< how loud, 0..1 */
static float vz_bass_avg;                   /**< the bass's recent power */
static uint32_t vz_since_beat;              /**< ms since the last beat */
static bool vz_is_beat;                     /**< the last viz_sound() found one */
static bool vz_beat_pending;                /**< a beat for viz_step() to kick with */
static float vz_kick;                       /**< the last beat's kick, 1 .. 0 */
static float vz_hue;                        /**< the colours' place, 0..VIZ_COLOURS */
static float vz_t;                          /**< time, ms */
static int vz_look;                         /**< the look showing (or blending from) */
static float vz_look_ms;                    /**< how long it's shown, ms */

/**
 * @brief The next random number.
 * @return 32 random bits
 */
static uint32_t rnd(void)
{
    vz_rng ^= vz_rng << 13;
    vz_rng ^= vz_rng >> 17;
    vz_rng ^= vz_rng << 5;
    return vz_rng;
}

/* (documented in saver_viz_core.h) */
bool viz_start(uint32_t seed, const uint32_t colours[VIZ_COLOURS])
{
    if (!vz) {
        vz = calloc(1, sizeof(*vz));
        if (!vz) {
            return false;
        }
        vz->pic[0] = malloc(VIZ_W * VIZ_W * sizeof(uint32_t));
        vz->pic[1] = malloc(VIZ_W * VIZ_W * sizeof(uint32_t));
        if (!vz->pic[0] || !vz->pic[1]) {
            viz_free();
            return false;
        }
        spec_init(&vz->sp);
    }
    memset(vz->pic[0], 0, VIZ_W * VIZ_W * sizeof(uint32_t));
    memset(vz->pic[1], 0, VIZ_W * VIZ_W * sizeof(uint32_t));
    memcpy(vz_colours, colours, sizeof(vz_colours));
    vz_cur = 0;
    vz_rng = seed * 2654435761u + 0x9E3779B9u;
    vz_rng = vz_rng ? vz_rng : 1;
    memset(vz_wave, 0, sizeof(vz_wave));
    memset(vz_band, 0, sizeof(vz_band));
    vz_env = VIZ_QUIET;
    vz_loud = 0;
    vz_bass_avg = 0;
    vz_since_beat = VZ_BEAT_GAP_MS;
    vz_is_beat = vz_beat_pending = false;
    vz_kick = 0;
    vz_hue = (float)(rnd() % (VIZ_COLOURS * 100)) / 100.0f;
    vz_t = 0;
    vz_look = (int)(rnd() % VIZ_PRESETS);
    vz_look_ms = 0;
    return true;
}

/* (documented in saver_viz_core.h) */
void viz_free(void)
{
    if (vz) {
        free(vz->pic[0]);
        free(vz->pic[1]);
        free(vz);
        vz = NULL;
    }
}

/* ---------------------------------------------------------------- the sound */

/* (documented in saver_viz_core.h) */
void viz_sound(const int16_t *pcm, float rate, uint32_t ms)
{
    if (!vz) {
        return;
    }
    const float dt = (float)(ms > 1000 ? 1000 : ms);
    /* the waveform: from a rising zero crossing in the older part, so a steady tone stands still */
    const int span = 2 * VIZ_WAVE, search = VIZ_FFT - span;
    float mean = 0;
    for (int i = 0; i < VIZ_FFT; i++) {
        mean += pcm[i];
    }
    mean /= VIZ_FFT;
    int start = search;                             /* (none found: the latest) */
    for (int i = search - 1; i > 0; i--) {
        if (pcm[i - 1] < mean && pcm[i] >= mean) {
            start = i;
            break;
        }
    }
    float peak = 0, power = 0;
    for (int i = 0; i < span; i++) {
        const float s = fabsf(pcm[start + i] - mean);
        peak = s > peak ? s : peak;
    }
    for (int i = 0; i < VIZ_FFT; i++) {
        const float s = pcm[i] - mean;
        power += s * s;
    }
    vz_env -= vz_env * (dt / 1500.0f > 1 ? 1 : dt / 1500.0f);   /* (the scale follows the loudest, falling slowly) */
    vz_env = peak > vz_env ? peak : vz_env;
    vz_env = vz_env < VIZ_QUIET ? VIZ_QUIET : vz_env;
    for (int i = 0; i < VIZ_WAVE; i++) {
        float w = (pcm[start + 2 * i] - mean) / vz_env;
        vz_wave[i] = w > 1 ? 1 : w < -1 ? -1 : w;
    }
    const float rms_db = 10.0f * log10f(power / VIZ_FFT / (32768.0f * 32768.0f) + 1e-12f);
    vz_loud = (rms_db + 55.0f) / 40.0f;
    vz_loud = vz_loud < 0 ? 0 : vz_loud > 1 ? 1 : vz_loud;

    /* the spectrum's bands, 60 Hz to 8 kHz */
    spec_run(&vz->sp, pcm, vz->db);
    const float bin_hz = rate / SPEC_N, f_hi = rate / 2 < 8000 ? rate / 2 : 8000;
    for (int b = 0; b < VIZ_BANDS; b++) {
        const float f0 = 60.0f * powf(f_hi / 60.0f, (float)b / VIZ_BANDS);
        const float f1 = 60.0f * powf(f_hi / 60.0f, (float)(b + 1) / VIZ_BANDS);
        int i0 = (int)(f0 / bin_hz + 0.5f), i1 = (int)(f1 / bin_hz + 0.5f);
        i0 = i0 < 1 ? 1 : i0 > SPEC_BINS - 1 ? SPEC_BINS - 1 : i0;
        i1 = i1 < i0 ? i0 : i1 > SPEC_BINS - 1 ? SPEC_BINS - 1 : i1;
        float top = -200;
        for (int i = i0; i <= i1; i++) {
            top = vz->db[i] > top ? vz->db[i] : top;
        }
        float lv = (top + 85.0f) / 55.0f;
        lv = lv < 0 ? 0 : lv > 1 ? 1 : lv;
        const float fell = vz_band[b] - dt / 400.0f;  /* (falling back over 0.4 s) */
        vz_band[b] = lv > fell ? lv : fell < 0 ? 0 : fell;
    }

    /* the beats: the bass's power jumping over its recent average */
    float bass = 0;
    for (int i = (int)(50 / bin_hz); i <= (int)(200 / bin_hz) && i < SPEC_BINS; i++) {
        bass += powf(10.0f, vz->db[i] / 10.0f);
    }
    vz_since_beat += (uint32_t)dt;
    vz_is_beat = bass > VZ_BEAT_RATIO * vz_bass_avg && bass > VZ_BEAT_MIN && vz_since_beat >= VZ_BEAT_GAP_MS;
    if (vz_is_beat) {
        vz_since_beat = 0;
        vz_beat_pending = true;
    }
    if (bass > vz_bass_avg) {                       /* (up at once: a steady bass is one beat; down over 0.4 s) */
        vz_bass_avg = bass;
    } else {
        vz_bass_avg += (bass - vz_bass_avg) * (dt / 400.0f > 1 ? 1 : dt / 400.0f);
    }
}

/* ---------------------------------------------------------------- the picture */

/**
 * @brief A colour of the cycle.
 * @param[in] h  its place, any (taken round VIZ_COLOURS)
 * @param[in] lit  its brightness, 0..1
 * @return 0xRRGGBB
 */
static uint32_t cycle(float h, float lit)
{
    h = fmodf(h, (float)VIZ_COLOURS);
    h = h < 0 ? h + VIZ_COLOURS : h;
    const int i = (int)h % VIZ_COLOURS, j = (i + 1) % VIZ_COLOURS;
    const float t = h - (float)(int)h;
    uint32_t out = 0;
    for (int sh = 0; sh <= 16; sh += 8) {
        const float a = (float)((vz_colours[i] >> sh) & 0xFF), b = (float)((vz_colours[j] >> sh) & 0xFF);
        int c = (int)((a + (b - a) * t) * lit);
        out |= (uint32_t)(c > 255 ? 255 : c) << sh;
    }
    return out;
}

/**
 * @brief A dot (2 x 2) drawn, each channel the brighter of it and what's there.
 * @param[in,out] pic  the picture
 * @param[in] x  px
 * @param[in] y  px
 * @param[in] c  0xRRGGBB
 */
static void dot(uint32_t *pic, int x, int y, uint32_t c)
{
    if (x < 0 || y < 0 || x >= VIZ_W - 1 || y >= VIZ_W - 1) {
        return;
    }
    for (int k = 0; k < 4; k++) {
        uint32_t *p = pic + (y + (k >> 1)) * VIZ_W + x + (k & 1);
        const uint32_t q = *p;
        const uint32_t r = ((q & 0xFF0000) > (c & 0xFF0000) ? q : c) & 0xFF0000;
        const uint32_t g = ((q & 0xFF00) > (c & 0xFF00) ? q : c) & 0xFF00;
        const uint32_t b = ((q & 0xFF) > (c & 0xFF) ? q : c) & 0xFF;
        *p = r | g | b;
    }
}

/**
 * @brief A line of dots.
 * @param[in,out] pic  the picture
 * @param[in] x0  from, px
 * @param[in] y0  px
 * @param[in] x1  to, px
 * @param[in] y1  px
 * @param[in] c  0xRRGGBB
 */
static void line(uint32_t *pic, float x0, float y0, float x1, float y1, uint32_t c)
{
    const float dx = x1 - x0, dy = y1 - y0;
    int n = (int)(fabsf(dx) > fabsf(dy) ? fabsf(dx) : fabsf(dy));
    n = n < 1 ? 1 : n > 2 * VIZ_W ? 2 * VIZ_W : n;
    for (int k = 0; k <= n; k++) {
        dot(pic, (int)(x0 + dx * k / n), (int)(y0 + dy * k / n), c);
    }
}

/**
 * @brief The look now: the one showing, or two blending.
 * @param[out] lk  the warp
 * @return the shape to draw (SH_*)
 */
static int look_now(look_t *lk)
{
    const look_t *a = &LOOKS[vz_look];
    if (vz_look_ms < VIZ_PRESET_MS) {
        *lk = *a;
        return a->shape;
    }
    const look_t *b = &LOOKS[(vz_look + 1) % VIZ_PRESETS];
    const float t = (vz_look_ms - VIZ_PRESET_MS) / VIZ_BLEND_MS;
    lk->zoom = a->zoom + (b->zoom - a->zoom) * t;
    lk->rot = a->rot + (b->rot - a->rot) * t;
    lk->swirl = a->swirl + (b->swirl - a->swirl) * t;
    lk->wobble = a->wobble + (b->wobble - a->wobble) * t;
    lk->rise = a->rise + (b->rise - a->rise) * t;
    lk->decay = a->decay + (b->decay - a->decay) * t;
    return t < 0.5f ? a->shape : b->shape;
}

/**
 * @brief The warp: the picture showing read through the mesh into the other, dimmed (bilinear, two channels at
 *        a time: red and blue in one word, green in another).
 * @param[in] lk  the look
 * @param[in] f  frames of 40 ms this step is
 */
static void warp(const look_t *lk, float f)
{
    const float c = VIZ_W / 2.0f, zoom = lk->zoom + 0.05f * vz_kick;
    const float s = powf(1.0f / zoom, f), lift = lk->rise * f, wob = lk->wobble * f;
    const int32_t top = ((VIZ_W - 1) << 16) - 1;
    for (int gy = 0; gy < VZ_NODES; gy++) {             /* where each corner of the mesh reads from */
        for (int gx = 0; gx < VZ_NODES; gx++) {
            const float dx = gx * VZ_CELL - c, dy = gy * VZ_CELL - c;
            float r = sqrtf(dx * dx + dy * dy) / c;
            r = r > 1 ? 1 : r;
            const float ang = (lk->rot + lk->swirl * (1 - r)) * f;
            const float ca = cosf(ang), sa = sinf(ang);
            float u = c + s * (ca * dx - sa * dy) + wob * sinf(dy * 0.045f + vz_t * 0.0021f);
            float v = c + s * (sa * dx + ca * dy) + lift + wob * sinf(dx * 0.045f + vz_t * 0.0017f);
            int32_t iu = (int32_t)(u * 65536.0f), iv = (int32_t)(v * 65536.0f);
            vz->mu[gy * VZ_NODES + gx] = iu < 0 ? 0 : iu > top ? top : iu;
            vz->mv[gy * VZ_NODES + gx] = iv < 0 ? 0 : iv > top ? top : iv;
        }
    }
    int dec = (int)(256.0f * powf(lk->decay, f));
    dec = dec > 255 ? 255 : dec;
    const uint32_t *src = vz->pic[vz_cur];
    uint32_t *dst = vz->pic[vz_cur ^ 1];
    int32_t eu[VZ_NODES], ev[VZ_NODES], deu[VZ_NODES], dev[VZ_NODES];
    for (int gy = 0; gy < VIZ_MESH; gy++) {             /* a row at a time (PSRAM likes it in order) */
        for (int gx = 0; gx < VZ_NODES; gx++) {         /* the mesh's columns down this band of rows */
            const int n = gy * VZ_NODES + gx;
            eu[gx] = vz->mu[n];
            ev[gx] = vz->mv[n];
            deu[gx] = (vz->mu[n + VZ_NODES] - eu[gx]) / VZ_CELL;
            dev[gx] = (vz->mv[n + VZ_NODES] - ev[gx]) / VZ_CELL;
        }
        for (int y = 0; y < VZ_CELL; y++) {
            uint32_t *out = dst + (gy * VZ_CELL + y) * VIZ_W;
            for (int gx = 0; gx < VIZ_MESH; gx++, out += VZ_CELL) {
                int32_t u = eu[gx], v = ev[gx];
                const int32_t du = (eu[gx + 1] - u) / VZ_CELL, dv = (ev[gx + 1] - v) / VZ_CELL;
                for (int x = 0; x < VZ_CELL; x++) {
                    const uint32_t *p = src + (v >> 16) * VIZ_W + (u >> 16);
                    const uint32_t fx = (u >> 8) & 0xFF, fy = (v >> 8) & 0xFF;
                    const uint32_t wy1 = (fy * dec) >> 8, wy0 = dec - wy1;
                    const uint32_t w00 = ((256 - fx) * wy0) >> 8, w01 = (fx * wy0) >> 8;
                    const uint32_t w10 = ((256 - fx) * wy1) >> 8, w11 = (fx * wy1) >> 8;
                    const uint32_t a = p[0], b = p[1], d = p[VIZ_W], e = p[VIZ_W + 1];
                    const uint32_t rb = ((a & 0xFF00FF) * w00 + (b & 0xFF00FF) * w01 + (d & 0xFF00FF) * w10 +
                                         (e & 0xFF00FF) * w11) >> 8;
                    const uint32_t g = ((a & 0xFF00) * w00 + (b & 0xFF00) * w01 + (d & 0xFF00) * w10 +
                                        (e & 0xFF00) * w11) >> 8;
                    out[x] = (rb & 0xFF00FF) | (g & 0xFF00);
                    u += du;
                    v += dv;
                }
            }
            for (int gx = 0; gx < VZ_NODES; gx++) {
                eu[gx] += deu[gx];
                ev[gx] += dev[gx];
            }
        }
    }
    vz_cur ^= 1;
}

/**
 * @brief The sound drawn over the picture, as the look's shape. In silence a slow idle wave (and idle spokes)
 *        joins it, fading out as the sound comes in (gone by -45 dBFS), so a quiet room still shows a moving
 *        picture; the sound's own (viz_wave_peak(), viz_band()) is left as heard.
 * @param[in] shape  SH_*
 */
static void draw(int shape)
{
    uint32_t *pic = vz->pic[vz_cur];
    float idle = 1.0f - 4.0f * vz_loud;
    idle = idle < 0 ? 0 : idle;
    float w[VIZ_WAVE], bd[VIZ_BANDS];                   /* (what's drawn: the sound, and the idle wave) */
    for (int i = 0; i < VIZ_WAVE; i++) {
        const float x = 2 * VZ_PI * i / VIZ_WAVE;
        w[i] = vz_wave[i] + idle * (0.35f * sinf(2 * x + vz_t * 0.0013f) + 0.2f * sinf(5 * x - vz_t * 0.0009f));
    }
    for (int b = 0; b < VIZ_BANDS; b++) {
        const float q = idle * 0.3f * (0.5f + 0.5f * sinf(b * 0.55f + vz_t * 0.0025f));
        bd[b] = vz_band[b] > q ? vz_band[b] : q;
    }
    const float c = VIZ_W / 2.0f, lit = 0.6f + 0.4f * (vz_loud > vz_kick ? vz_loud : vz_kick);
    uint32_t col[VIZ_WAVE / 16 + 1];                    /* (the colours along a stroke, every 16 points) */
    for (int k = 0; k <= VIZ_WAVE / 16; k++) {
        col[k] = cycle(vz_hue + 1.5f * k * 16 / VIZ_WAVE, lit);
    }
    switch (shape) {
    case SH_RING: {                                     /* the waveform round a ring, mirrored left and right */
        const float r0 = VIZ_W * 0.24f * (1 + 0.25f * vz_kick), amp = VIZ_W * 0.12f;
        float px = 0, py = 0;
        for (int i = 0; i < VIZ_WAVE; i++) {
            const float a = VZ_PI * i / (VIZ_WAVE - 1), r = r0 + amp * w[i];
            const float x = r * sinf(a), y = -r * cosf(a);
            if (i) {
                line(pic, c + px, c + py, c + x, c + y, col[i / 16]);
                line(pic, c - px, c + py, c - x, c + y, col[i / 16]);
            }
            px = x;
            py = y;
        }
        break;
    }
    case SH_SPOKES: {                                   /* the spectrum as spokes, mirrored, turning */
        const float turn = vz_t * 0.0004f;
        for (int b = 0; b < VIZ_BANDS; b++) {
            const float len = VIZ_W * (0.04f + 0.36f * bd[b]), r0 = VIZ_W * 0.05f;
            const uint32_t cb = cycle(vz_hue + (float)b * VIZ_COLOURS / VIZ_BANDS * 0.5f, lit);
            for (int side = -1; side <= 1; side += 2) {
                const float a = turn + side * VZ_PI * (b + 0.5f) / VIZ_BANDS;
                const float sx = sinf(a), sy = -cosf(a);
                line(pic, c + r0 * sx, c + r0 * sy, c + (r0 + len) * sx, c + (r0 + len) * sy, cb);
            }
        }
        break;
    }
    case SH_LINE: {                                     /* the waveform across, low down (the smoke rises from it) */
        const float y0 = VIZ_W * 0.80f, amp = VIZ_W * 0.14f;
        for (int i = 1; i < VIZ_WAVE; i++) {
            line(pic, (float)(i - 1) * (VIZ_W - 1) / (VIZ_WAVE - 1), y0 + amp * w[i - 1],
                 (float)i * (VIZ_W - 1) / (VIZ_WAVE - 1), y0 + amp * w[i], col[i / 16]);
        }
        break;
    }
    default: {                                          /* each sample against one a little later, four times round */
        const float amp = VIZ_W * 0.34f;
        for (int i = 1; i + VZ_PHASE_LAG < VIZ_WAVE; i++) {
            const float ax = amp * w[i - 1], ay = amp * w[i - 1 + VZ_PHASE_LAG];
            const float bx = amp * w[i], by = amp * w[i + VZ_PHASE_LAG];
            const uint32_t k = col[i / 16];
            line(pic, c + ax, c + ay, c + bx, c + by, k);
            line(pic, c - ay, c + ax, c - by, c + bx, k);
            line(pic, c - ax, c - ay, c - bx, c - by, k);
            line(pic, c + ay, c - ax, c + by, c - bx, k);
        }
        break;
    }
    }
}

/* (documented in saver_viz_core.h) */
void viz_step(uint32_t ms)
{
    if (!vz) {
        return;
    }
    const float dt = (float)(ms > 200 ? 200 : ms);
    vz_t += dt;
    vz_look_ms += dt;
    if (vz_look_ms >= VIZ_PRESET_MS + VIZ_BLEND_MS) {
        vz_look = (vz_look + 1) % VIZ_PRESETS;
        vz_look_ms -= VIZ_PRESET_MS + VIZ_BLEND_MS;
    }
    if (vz_beat_pending) {                              /* a beat: a kick, the colours on */
        vz_beat_pending = false;
        vz_kick = 1;
        vz_hue += 1.0f;
    }
    look_t lk;
    const int shape = look_now(&lk);
    warp(&lk, dt / VZ_FRAME_MS);
    draw(shape);
    vz_kick *= expf(-dt / VZ_KICK_MS);
    vz_hue += dt * 0.00015f * VIZ_COLOURS;             /* (round the colours each 6.7 s or so) */
}

/* (documented in saver_viz_core.h) */
void viz_frame(uint16_t *out)
{
    if (!vz) {
        return;
    }
    const uint32_t *pic = vz->pic[vz_cur];
    for (int y = 0; y < VIZ_W; y++) {
        uint16_t *o = out + VIZ_SCALE * y * VIZ_SCREEN;
        const uint32_t *row = pic + y * VIZ_W;
        for (int x = 0; x < VIZ_W; x++) {
            const uint32_t p = row[x];
            const uint16_t c = (uint16_t)(((p >> 8) & 0xF800) | ((p >> 5) & 0x07E0) | ((p >> 3) & 0x1F));
            for (int k = 0; k < VIZ_SCALE; k++) {
                o[VIZ_SCALE * x + k] = c;
            }
        }
        for (int k = 1; k < VIZ_SCALE; k++) {           /* (the row again, below) */
            uint16_t *dup = out + (VIZ_SCALE * y + k) * VIZ_SCREEN;
            for (int x = 0; x < VIZ_SCREEN; x++) {
                dup[x] = o[x];
            }
        }
    }
}

/* (documented in saver_viz_core.h) */
const uint32_t *viz_picture(void)
{
    return vz ? vz->pic[vz_cur] : NULL;
}

/* (documented in saver_viz_core.h) */
uint32_t viz_pixel(int x, int y)
{
    return vz ? vz->pic[vz_cur][y * VIZ_W + x] : 0;
}

/* (documented in saver_viz_core.h) */
int viz_preset(void)
{
    return vz_look_ms >= VIZ_PRESET_MS + VIZ_BLEND_MS / 2 ? (vz_look + 1) % VIZ_PRESETS : vz_look;
}

/* (documented in saver_viz_core.h) */
void viz_preset_set(int p)
{
    vz_look = p % VIZ_PRESETS;
    vz_look_ms = 0;
}

/* (documented in saver_viz_core.h) */
bool is_viz_beat(void)
{
    return vz_is_beat;
}

/* (documented in saver_viz_core.h) */
float viz_wave_peak(void)
{
    float m = 0;
    for (int i = 0; i < VIZ_WAVE; i++) {
        m = fabsf(vz_wave[i]) > m ? fabsf(vz_wave[i]) : m;
    }
    return m;
}

/* (documented in saver_viz_core.h) */
float viz_band(int b)
{
    return vz_band[b];
}
