/**
 * @file ui_spectrum.h
 * @ingroup ui_spectrum
 * @brief The Spectrum analyzer screen (Home > Tools > Spectrum analyzer).
 */
#pragma once
#include <stdbool.h>
#include <lvgl.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @defgroup ui_spectrum Spectrum analyzer screen
 * @ingroup topic_tools
 * @brief What the microphones hear, live: the level at each frequency, 40 Hz to half the sample rate on a log
 *        axis. Bars (each column's level, falling back slowly, a peak mark above that holds a moment), or a
 *        waterfall (each spectrum a row of colour, the newest at the top, scrolling down): a tap on the graph
 *        switches between the two. Under it, the loudest frequency and its level. A worker on core 0 reads the
 *        microphones (MIC1 and MIC2 averaged) and makes a 1024-point spectrum each 512 samples
 *        (@ref spectrum_core); it runs only while the screen is shown. Gibberlink, which listens to the same
 *        microphones, pauses meanwhile and comes back on when the screen is left.
 * @{
 */

/**
 * @brief Builds the page into an empty screen. Can be called again after a theme change (the caller
 *        deletes the old screen; the view picked is kept).
 * @param[in] scr      the screen
 * @param[in] back_cb  runs on the back button
 */
void spectrum_ui_create(lv_obj_t *scr, lv_event_cb_t back_cb);
/**
 * @brief The page is loaded or left: the microphones and the worker run only while shown (Gibberlink paused
 *        meanwhile).
 * @param[in] shown  true: loaded
 */
void spectrum_ui_set_shown(bool shown);
/**
 * @brief The waterfall is the view shown (else the bars).
 * @return true if so
 */
bool is_spectrum_waterfall(void);

/** @} */

#ifdef __cplusplus
}
#endif
