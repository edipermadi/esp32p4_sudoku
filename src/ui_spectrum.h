/**
 * @file ui_spectrum.h
 * @ingroup ui_spectrum
 * @brief The Spectrum analyzer and Note spectrum screen (Home > Tools > Spectrum analyzer, Note spectrum).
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
 *
 *        Note spectrum is the same screen by note: a column for each note from A2 (110 Hz) to C8 (4186 Hz),
 *        64 of them, a grid line at each C, a strip of piano keys under the graph lighting the notes sounding,
 *        and their names under it (a chord's notes, low to high). The notes are read by a constant-Q analysis
 *        (notes_t, @ref spectrum_core): about 34 cycles of each note, so the lowest, A2, takes 0.3 s.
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
 * @brief Which kind the screen shows next time it's loaded: by note (Note spectrum) or by frequency (Spectrum
 *        analyzer). Ignored while it is shown.
 * @param[in] notes  true: by note
 */
void spectrum_ui_set_notes(bool notes);
/**
 * @brief The screen is the Note spectrum (by note).
 * @return true if so
 */
bool is_spectrum_notes(void);
/**
 * @brief The waterfall is the view shown (else the bars).
 * @return true if so
 */
bool is_spectrum_waterfall(void);

/** @} */

#ifdef __cplusplus
}
#endif
