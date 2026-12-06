/**
 * @file spectrum_core.h
 * @ingroup spectrum_core
 * @brief The spectrum analyzer's sums: a windowed FFT of the microphones' samples, its bins as dBFS, the bins
 *        spread over columns on a log frequency axis, and the waterfall's colours. Plain C (tested on the PC).
 */
#pragma once
#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @defgroup spectrum_core Spectrum analyzer's sums
 * @ingroup topic_tools
 * @brief A 1024-point FFT (radix 2, in place, single precision) behind a Hann window; each bin's power as dB
 *        under full scale (a full-scale sine reads 0 dB in its bin); the bins spread over a log frequency axis
 *        (a column wider than a bin takes its loudest, a narrower one is read between the two nearest); a
 *        level in a dB range as 0..255; and the colour map (black, blue, purple, red, orange, yellow, white).
 *        And the notes: each MIDI note's level by a constant-Q analysis (notes_t), the notes' names and
 *        frequencies, and the notes sounding (a chord's).
 * @{
 */

#define SPEC_N      1024                /**< the FFT's size, samples */
#define SPEC_BINS   (SPEC_N / 2)        /**< the bins kept (0 Hz up to just under half the rate) */

/** @brief The FFT's tables and work arrays (about 20 KB: the caller allocates it, then spec_init()). */
typedef struct {
    float win[SPEC_N];                  /**< the Hann window */
    float cs[SPEC_N / 2];               /**< the twiddles' cosines */
    float sn[SPEC_N / 2];               /**< and sines */
    float re[SPEC_N];                   /**< the work: real parts */
    float im[SPEC_N];                   /**< imaginary parts */
} spec_t;

/**
 * @brief Fills the window and the twiddles.
 * @param[out] s  the tables
 */
void spec_init(spec_t *s);

/**
 * @brief The FFT of s->re / s->im, in place (radix 2, decimation in time; the output in natural order).
 * @param[in,out] s  the tables, and the data
 */
void spec_fft(spec_t *s);

/**
 * @brief A block of samples' spectrum: windowed, transformed, each bin's power in dB under full scale.
 * @param[in,out] s  the tables (its work arrays are overwritten)
 * @param[in] pcm  SPEC_N samples
 * @param[out] db  SPEC_BINS levels, dBFS (at least -200)
 */
void spec_run(spec_t *s, const int16_t *pcm, float *db);

/**
 * @brief The frequency at a column of a log axis.
 * @param[in] col  the column, 0..cols-1 (fractions allowed)
 * @param[in] cols  the columns
 * @param[in] f_lo  the left edge's frequency, Hz (above 0)
 * @param[in] f_hi  the right edge's, Hz
 * @return Hz
 */
float spec_col_hz(float col, int cols, float f_lo, float f_hi);

/**
 * @brief The column of a log axis at a frequency (the inverse of spec_col_hz()).
 * @param[in] hz  the frequency, Hz (above 0)
 * @param[in] cols  the columns
 * @param[in] f_lo  the left edge's frequency, Hz
 * @param[in] f_hi  the right edge's, Hz
 * @return the column (fractional; outside 0..cols-1 when off the axis)
 */
float spec_hz_col(float hz, int cols, float f_lo, float f_hi);

/** @brief Where a column of the log axis reads its level from (spec_plan()). */
typedef struct {
    int16_t i0;                         /**< the first bin of its span (or the lower of the two nearest) */
    int16_t i1;                         /**< the last bin of its span (below i0: read between i0 and i0 + 1) */
    float t;                            /**< then how far towards i0 + 1, 0..1 */
} spec_col_t;

/**
 * @brief Works out once where each column of a log frequency axis reads its level (see spec_columns()).
 * @param[in] rate  the sample rate, Hz
 * @param[in] f_lo  the axis' left edge, Hz (above 0)
 * @param[in] f_hi  its right edge, Hz (at most rate / 2)
 * @param[in] cols  the columns
 * @param[out] plan  cols entries
 */
void spec_plan(float rate, float f_lo, float f_hi, int cols, spec_col_t *plan);

/**
 * @brief The bins spread over the columns as planned (spec_plan()): the same as spec_columns(), without
 *        the axis' sums each time.
 * @param[in] db  SPEC_BINS levels, dB
 * @param[in] plan  cols entries
 * @param[in] cols  the columns
 * @param[out] out  cols levels, dB
 */
void spec_apply(const float *db, const spec_col_t *plan, int cols, float *out);

/**
 * @brief The bins spread over the columns of a log frequency axis: a column spanning a bin or more takes the
 *        loudest bin in its span, a narrower one is read between the two bins nearest its centre.
 * @param[in] db  SPEC_BINS levels, dB
 * @param[in] rate  the sample rate, Hz
 * @param[in] f_lo  the axis' left edge, Hz (above 0)
 * @param[in] f_hi  its right edge, Hz (at most rate / 2)
 * @param[in] cols  the columns
 * @param[out] out  cols levels, dB
 */
void spec_columns(const float *db, float rate, float f_lo, float f_hi, int cols, float *out);

/**
 * @brief A level in a range as 0..255.
 * @param[in] db  the level, dB
 * @param[in] floor_db  what reads 0
 * @param[in] top_db  what reads 255 (above floor_db)
 * @return 0..255 (clamped)
 */
uint8_t spec_level(float db, float floor_db, float top_db);

/**
 * @brief The loudest bin above a frequency, its frequency refined between its neighbours (a parabola through
 *        the three levels).
 * @param[in] db  SPEC_BINS levels, dB
 * @param[in] rate  the sample rate, Hz
 * @param[in] f_min  bins below this are left out, Hz
 * @param[out] hz  gets its frequency, Hz
 * @return its level, dB
 */
float spec_peak(const float *db, float rate, float f_min, float *hz);

/**
 * @brief The waterfall's colour map: black, dark blue, purple, red, orange, yellow, white.
 * @param[in] u  0..255
 * @return the colour, RGB888 (0xRRGGBB)
 */
uint32_t spec_heat(uint8_t u);

/* ---------------------------------------------------------------- the notes (a constant-Q analysis) */

#define NOTE_COUNT  128                 /**< MIDI notes 0 (C-1, 8.18 Hz) to 127 (G9, 12544 Hz): the levels' array */
#define NT_LEVELS   11                  /**< the rates: the input's, then each half the one before */
#define NT_TAPS     19                  /**< the half-band filter's taps (between two rates) */
#define NT_RING     256                 /**< each rate's latest samples kept (a note's window fits) */

/**
 * @brief The note analysis: the input halved in rate again and again (a half-band filter, then every other
 *        sample), and each note read at the lowest rate that still holds it (at least 3.6 samples a cycle)
 *        through a Hann-windowed kernel 33.6 of its cycles long, so the semitones either side fall on the
 *        window's first zeros. Notes an octave apart are read at rates an octave apart: twelve kernels serve
 *        all 128. About 37 KB: the caller allocates it, then notes_init().
 */
typedef struct {
    float fs;                           /**< the input's rate, Hz */
    int lo;                             /**< the lowest note read */
    int hi;                             /**< the highest */
    float taps[NT_TAPS];                /**< the half-band filter */
    float hist[NT_LEVELS][2 * NT_TAPS]; /**< each rate's last NT_TAPS samples, for the filter to the next (each
                                             twice, NT_TAPS apart: the filter reads them in one run) */
    uint8_t hist_pos[NT_LEVELS];        /**< where the next goes */
    uint8_t odd[NT_LEVELS];             /**< every other sample makes one at the next rate */
    float ring[NT_LEVELS][NT_RING];     /**< each rate's latest samples */
    uint32_t count[NT_LEVELS];          /**< samples there have been at each rate */
    int8_t level[NOTE_COUNT];           /**< the rate each note is read at */
    int16_t len[12];                    /**< each pitch class' kernel's length, samples */
    float norm[12];                     /**< and the scale making a full-scale sine 0 dB */
    float kre[12][NT_RING];             /**< the kernels: window x cosine */
    float kim[12][NT_RING];             /**< window x -sine */
} notes_t;

/**
 * @brief Sets the analysis up for an input rate and a range of notes (and empties it).
 * @param[out] nt  the analysis
 * @param[in] fs  the input's rate, Hz: at least 3.6 x the top note's frequency (24000: up to E8, note 112;
 *                48000: all 128)
 * @param[in] lo  the lowest note read, 0..127
 * @param[in] hi  the highest, lo..127
 */
void notes_init(notes_t *nt, float fs, int lo, int hi);

/**
 * @brief Samples in (through every rate).
 * @param[in,out] nt  the analysis
 * @param[in] x  the samples, full scale +-32768
 * @param[in] n  how many
 */
void notes_push(notes_t *nt, const float *x, int n);

/**
 * @brief Each note's level now: the latest window at its rate, dB under full scale (a full-scale sine at the
 *        note reads 0 dB). A note whose window isn't filled yet (the lowest take longest), or outside the
 *        range, reads -200.
 * @param[in] nt  the analysis
 * @param[out] db  NOTE_COUNT levels
 */
void notes_levels(const notes_t *nt, float *db);

/**
 * @brief A note's frequency (A4, note 69, at 440 Hz; equal temperament).
 * @param[in] note  0..127
 * @return Hz
 */
float note_hz(int note);

/**
 * @brief A note's name: "C4" (note 60), "C#4", "C-1" (note 0), "G9" (note 127).
 * @param[in] note  0..127
 * @param[out] out  gets the name (at least 5 bytes)
 */
void note_name(int note, char *out);

/**
 * @brief The notes sounding: each a peak standing at least rise_db over the notes either side (a tone's
 *        neighbours are far under it; noise's bumps aren't), at least floor_db, and within within_db of the
 *        loudest; the loudest max of them, in order of pitch.
 * @param[in] db  NOTE_COUNT levels, dB
 * @param[in] floor_db  quieter isn't a note
 * @param[in] within_db  nor more than this under the loudest
 * @param[in] rise_db  nor less than this over both neighbours
 * @param[out] out  gets the notes, low to high
 * @param[in] max  out's room
 * @return how many
 */
int notes_peaks(const float *db, float floor_db, float within_db, float rise_db, int *out, int max);

/** @} */

#ifdef __cplusplus
}
#endif
