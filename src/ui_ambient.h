/**
 * @file ui_ambient.h
 * @ingroup ui_ambient
 * @brief The Sounds screen (Home > Sounds): ambient sounds to play while solving or to fall asleep to.
 */
#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <lvgl.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @defgroup ui_ambient Sounds screen
 * @ingroup topic_sounds
 * @brief Fourteen tiles (Rain, Storm, Wind ... White noise), each with its own volume bar; a tap on the
 *        tile puts a sound in the mix or takes it out, a tap on its bar opens a dialog with a large slider. Play / Pause and the mix's volume at the top, the
 *        sounds' credits at the bottom. The mix plays on after the screen is left; when the screen
 *        turns off it fades out and pauses, unless the screen saver chosen is Dark: then it plays on (ui_saver.c); Home's button says what's playing. The sounds are in the flash
 *        (`tools/ambient_sounds.py`, `make sounds`), their icons on the card; a tile whose sound isn't flashed is
 *        greyed out. Sounds and Gibberlink
 *        (Settings > Sound) are never on together: playing the sounds switches Gibberlink off, and
 *        switching Gibberlink on pauses them. The playing itself:
 *        @ref ambient_core.
 * @{
 */

/**
 * @brief Builds the page into an empty screen. Can be called again after a theme change (the
 *        caller deletes the old screen).
 * @param[in] scr      the screen
 * @param[in] back_cb  runs on the back button
 */
void ambient_ui_create(lv_obj_t *scr, lv_event_cb_t back_cb);

/**
 * @brief The page is loaded or left: the card looked at again, or the mix saved.
 * @param[in] shown  true: loaded
 */
void ambient_ui_set_shown(bool shown);

/**
 * @brief Home's line under Sounds: what's playing, or what the page is.
 * @param[out] buf  gets it
 * @param[in] n  its size
 */
void ambient_home_line(char *buf, size_t n);

/** @} */

#ifdef __cplusplus
}
#endif
