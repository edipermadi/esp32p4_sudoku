/**
 * @file spectrum_core.c
 * @ingroup spectrum_core
 * @brief The spectrum analyzer's sums: the FFT, the levels, the log axis and the colour map.
 */
#include "spectrum_core.h"
#include <math.h>

#define SPEC_PI 3.14159265358979f       /**< pi, single precision */

/* (documented in spectrum_core.h) */
void spec_init(spec_t *s)
{
    for (int i = 0; i < SPEC_N; i++) {
        s->win[i] = 0.5f - 0.5f * cosf(2.0f * SPEC_PI * (float)i / (float)SPEC_N);   /* (periodic Hann) */
    }
    for (int i = 0; i < SPEC_N / 2; i++) {
        s->cs[i] = cosf(2.0f * SPEC_PI * (float)i / (float)SPEC_N);
        s->sn[i] = -sinf(2.0f * SPEC_PI * (float)i / (float)SPEC_N);
    }
}

/* (documented in spectrum_core.h) */
void spec_fft(spec_t *s)
{
    float *re = s->re, *im = s->im;
    for (int i = 1, j = 0; i < SPEC_N; i++) {          /* bit-reversed order */
        int bit = SPEC_N >> 1;
        for (; j & bit; bit >>= 1) {
            j ^= bit;
        }
        j ^= bit;
        if (i < j) {
            float t = re[i];
            re[i] = re[j];
            re[j] = t;
            t = im[i];
            im[i] = im[j];
            im[j] = t;
        }
    }
    for (int len = 2; len <= SPEC_N; len <<= 1) {     /* the butterflies, stage by stage */
        int half = len >> 1, step = SPEC_N / len;
        for (int i = 0; i < SPEC_N; i += len) {
            for (int k = 0; k < half; k++) {
                float wr = s->cs[k * step], wi = s->sn[k * step];
                int a = i + k, b = a + half;
                float xr = re[b] * wr - im[b] * wi;
                float xi = re[b] * wi + im[b] * wr;
                re[b] = re[a] - xr;
                im[b] = im[a] - xi;
                re[a] += xr;
                im[a] += xi;
            }
        }
    }
}

/* (documented in spectrum_core.h) */
void spec_run(spec_t *s, const int16_t *pcm, float *db)
{
    for (int i = 0; i < SPEC_N; i++) {
        s->re[i] = (float)pcm[i] * s->win[i];
        s->im[i] = 0.0f;
    }
    spec_fft(s);
    /* a full-scale sine (amplitude 32768) peaks at 32768 * N / 4 in its bin (the window's gain is 1/2, and
     * half the energy is in the mirror bin) */
    const float full = 32768.0f * (float)SPEC_N / 4.0f;
    const float ref = 1.0f / (full * full);
    for (int i = 0; i < SPEC_BINS; i++) {
        float p = (s->re[i] * s->re[i] + s->im[i] * s->im[i]) * ref;
        db[i] = p > 1e-20f ? 10.0f * log10f(p) : -200.0f;
    }
}

/* (documented in spectrum_core.h) */
float spec_col_hz(float col, int cols, float f_lo, float f_hi)
{
    return f_lo * powf(f_hi / f_lo, col / (float)(cols > 1 ? cols - 1 : 1));
}

/* (documented in spectrum_core.h) */
float spec_hz_col(float hz, int cols, float f_lo, float f_hi)
{
    return logf(hz / f_lo) / logf(f_hi / f_lo) * (float)(cols > 1 ? cols - 1 : 1);
}

/**
 * @brief Where one column reads its level (spec_plan()).
 * @param[in] c  the column
 * @param[in] rate  the sample rate, Hz
 * @param[in] f_lo  the axis' left edge, Hz
 * @param[in] f_hi  its right edge, Hz
 * @param[in] cols  the columns
 * @return its entry
 */
static spec_col_t plan_col(int c, float rate, float f_lo, float f_hi, int cols)
{
    const float per_bin = rate / (float)SPEC_N;        /* Hz a bin */
    float b0 = spec_col_hz((float)c - 0.5f, cols, f_lo, f_hi) / per_bin;   /* the column's span, in bins */
    float b1 = spec_col_hz((float)c + 0.5f, cols, f_lo, f_hi) / per_bin;
    int i0 = (int)ceilf(b0), i1 = (int)floorf(b1);
    i1 = i1 >= SPEC_BINS ? SPEC_BINS - 1 : i1;
    i0 = i0 < 0 ? 0 : i0;
    spec_col_t p = {(int16_t)i0, (int16_t)i1, 0.0f};
    if (i1 < i0) {                                       /* narrower than a bin: between the two nearest */
        float b = spec_col_hz((float)c, cols, f_lo, f_hi) / per_bin;
        int i = (int)b;
        if (i >= SPEC_BINS - 1) {
            p.i0 = SPEC_BINS - 2;
            p.t = 1.0f;
        } else {
            p.i0 = (int16_t)i;
            p.t = b - (float)i;
        }
        p.i1 = (int16_t)(p.i0 - 1);
    }
    return p;
}

/* (documented in spectrum_core.h) */
void spec_plan(float rate, float f_lo, float f_hi, int cols, spec_col_t *plan)
{
    for (int c = 0; c < cols; c++) {
        plan[c] = plan_col(c, rate, f_lo, f_hi, cols);
    }
}

/**
 * @brief One column's level as planned.
 * @param[in] db  SPEC_BINS levels, dB
 * @param[in] p  its entry
 * @return dB
 */
static float apply_col(const float *db, const spec_col_t *p)
{
    if (p->i1 >= p->i0) {                               /* a bin or more: the loudest */
        float m = db[p->i0];
        for (int i = p->i0 + 1; i <= p->i1; i++) {
            m = db[i] > m ? db[i] : m;
        }
        return m;
    }
    return db[p->i0] + (db[p->i0 + 1] - db[p->i0]) * p->t;
}

/* (documented in spectrum_core.h) */
void spec_apply(const float *db, const spec_col_t *plan, int cols, float *out)
{
    for (int c = 0; c < cols; c++) {
        out[c] = apply_col(db, &plan[c]);
    }
}

/* (documented in spectrum_core.h) */
void spec_columns(const float *db, float rate, float f_lo, float f_hi, int cols, float *out)
{
    for (int c = 0; c < cols; c++) {
        spec_col_t p = plan_col(c, rate, f_lo, f_hi, cols);
        out[c] = apply_col(db, &p);
    }
}

/* (documented in spectrum_core.h) */
uint8_t spec_level(float db, float floor_db, float top_db)
{
    float u = (db - floor_db) * 255.0f / (top_db - floor_db);
    return u <= 0.0f ? 0 : u >= 255.0f ? 255 : (uint8_t)(u + 0.5f);
}

/* (documented in spectrum_core.h) */
float spec_peak(const float *db, float rate, float f_min, float *hz)
{
    const float per_bin = rate / (float)SPEC_N;
    int lo = (int)ceilf(f_min / per_bin);
    if (lo < 1) {
        lo = 1;
    }
    int best = lo;
    for (int i = lo + 1; i < SPEC_BINS - 1; i++) {
        if (db[i] > db[best]) {
            best = i;
        }
    }
    float d = 0.0f, a = db[best - 1], b = db[best], c = db[best + 1];
    float den = a - 2.0f * b + c;
    if (best + 1 < SPEC_BINS && den < 0.0f) {
        d = 0.5f * (a - c) / den;                     /* (the parabola's top, within half a bin) */
        d = d < -0.5f ? -0.5f : d > 0.5f ? 0.5f : d;
    }
    *hz = ((float)best + d) * per_bin;
    return b - 0.25f * (a - c) * d;
}

/* (documented in spectrum_core.h) */
uint32_t spec_heat(uint8_t u)
{
    static const uint32_t STOP[7] = {0x000000, 0x10106A, 0x7A1FA2, 0xD7263D, 0xF4801F, 0xFFD93A, 0xFFFFFF};
    int x = u * 6;                                      /* 0..1530: six spans of 255 */
    int seg = x / 255 < 5 ? x / 255 : 5;
    int t = x - seg * 255;
    uint32_t p = STOP[seg], q = STOP[seg + 1], out = 0;
    for (int sh = 16; sh >= 0; sh -= 8) {               /* red, green, blue */
        int a = (int)((p >> sh) & 255), b = (int)((q >> sh) & 255);
        out |= (uint32_t)(a + (b - a) * t / 255) << sh;
    }
    return out;
}
