/**
 * @file saver_viz_core.h
 * @ingroup saver_viz_core
 * @brief A music visualizer of what the microphones hear, for the screen saver, without LVGL (drawn by
 *        ui_saver_viz.c).
 */
#pragma once
#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @defgroup saver_viz_core Music visualizer core
 * @ingroup ui_sudoku
 * @brief A feedback picture, as the music players' visualizers make them: each frame the last one is warped a
 *        little (zoomed, turned, swirled, rippled or lifted, by a mesh of VIZ_MESH x VIZ_MESH cells: the warp
 *        is worked out at their corners and interpolated between), dimmed, and the sound drawn over it. So
 *        what's drawn leaves trails that stream into a tunnel, a whirlpool, rising smoke ...
 *
 * The sound (viz_sound()): the latest VIZ_FFT samples. The waveform, VIZ_WAVE points from a rising zero
 * crossing (so a steady tone stands still), scaled by a level that follows the loudest recently (so quiet
 * music fills the picture too, and silence stays a calm line); VIZ_BANDS bands of its spectrum (spectrum_core),
 * 60 Hz to 8 kHz on a log scale; and the beats: the bass (50 to 200 Hz) jumping to twice its recent level (which
 * follows a louder bass at once and a quieter one over 0.4 s, so a held bass note is one beat).
 * A beat kicks the zoom and moves the colours on.
 *
 * VIZ_PRESETS looks, each a warp and a shape drawn (the waveform as a ring, as a line, as a phase portrait:
 * each sample against one a little later; or the spectrum as spokes), in 3Blue1Brown's colours cycling. Each
 * shows VIZ_PRESET_MS, then blends into the next over VIZ_BLEND_MS.
 *
 * The picture is VIZ_W x VIZ_W pixels (0xRRGGBB), kept twice (the warp reads one and writes the other), and
 * scaled up VIZ_SCALE times into the screen's RGB565 (viz_frame(), or the board's PPA). Its memory comes from
 * malloc() (PSRAM on the board). (At 360 x 360 a warp took 45 ms on the board: the PSRAM, shared with the
 * display, moves about 25 MB a second while the screen refreshes. 240 x 240 more than halves it, and keeps 8
 * bits a colour, so the trails fade smoothly.)
 * @{
 */

#define VIZ_W           240                 /**< the picture's pixels a side (each 3 x 3 on the screen) */
#define VIZ_SCREEN      720                 /**< a frame's size, px */
#define VIZ_SCALE       (VIZ_SCREEN / VIZ_W)    /**< the screen's pixels a side to each of the picture's */
#define VIZ_MESH        16                  /**< the warp's mesh: cells a side (15 px each) */
#define VIZ_FFT         1024                /**< the samples viz_sound() takes (SPEC_N) */
#define VIZ_WAVE        256                 /**< the waveform's points */
#define VIZ_BANDS       32                  /**< the spectrum's bands */
#define VIZ_PRESETS     4                   /**< the looks */
#define VIZ_PRESET_MS   20000               /**< a look shows this long, ms */
#define VIZ_BLEND_MS    3000                /**< then blends into the next over this, ms */
#define VIZ_QUIET       400                 /**< the waveform's scale is never under this (-38 dBFS): silence is calm */
#define VIZ_COLOURS     7                   /**< the colours viz_start() takes, cycled through */

/**
 * @brief Starts: the memory taken (if it isn't yet), the picture black, a look picked by the seed.
 * @param[in] seed  the random seed (the same seed and sound, the same pictures)
 * @param[in] colours  VIZ_COLOURS colours to cycle through, 0xRRGGBB
 * @return false if there was no memory
 */
bool viz_start(uint32_t seed, const uint32_t colours[VIZ_COLOURS]);
/** @brief Gives the memory back (viz_start() takes it again). */
void viz_free(void);
/**
 * @brief The latest sound heard: its waveform, spectrum and beats, for the next viz_step().
 * @param[in] pcm  the latest VIZ_FFT samples (mono), oldest first
 * @param[in] rate  their rate, Hz
 * @param[in] ms  time since the last call, ms (the levels' fall, the beats' spacing)
 */
void viz_sound(const int16_t *pcm, float rate, uint32_t ms);
/**
 * @brief The picture moves on: the last one warped and dimmed (as far as ms takes them: a frame is 40 ms), the
 *        sound drawn over it; the looks move on.
 * @param[in] ms  time since the last step, ms (at most 200 is used)
 */
void viz_step(uint32_t ms);
/**
 * @brief The picture, scaled up VIZ_SCALE times, as the screen's RGB565.
 * @param[out] out  VIZ_SCREEN x VIZ_SCREEN pixels
 */
void viz_frame(uint16_t *out);
/**
 * @brief The picture itself (for a scaler: the board's PPA), until the next viz_step().
 * @return VIZ_W x VIZ_W pixels, 0xRRGGBB (the top byte 0), or NULL before viz_start()
 */
const uint32_t *viz_picture(void);
/**
 * @brief A pixel of the picture.
 * @param[in] x  0..VIZ_W-1
 * @param[in] y  0..VIZ_W-1
 * @return 0xRRGGBB
 */
uint32_t viz_pixel(int x, int y);
/**
 * @brief The look showing (for the tests and devctl).
 * @return 0..VIZ_PRESETS-1
 */
int viz_preset(void);
/**
 * @brief Shows a look now, for VIZ_PRESET_MS (no blend).
 * @param[in] p  0..VIZ_PRESETS-1
 */
void viz_preset_set(int p);
/**
 * @brief The last viz_sound() found a beat.
 * @return true if so
 */
bool is_viz_beat(void);
/**
 * @brief The waveform's largest point, as drawn: 1 when the sound is as loud as it's been lately.
 * @return 0..1
 */
float viz_wave_peak(void);
/**
 * @brief A band of the spectrum, as drawn.
 * @param[in] b  0..VIZ_BANDS-1
 * @return 0..1
 */
float viz_band(int b);

/** @} */

#ifdef __cplusplus
}
#endif
