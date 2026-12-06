/**
 * @file ui_tools.h
 * @ingroup ui_tools
 * @brief The Tools screen (Home > Tools): a card per tool.
 */
#pragma once
#include <lvgl.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @defgroup ui_tools Tools screen
 * @ingroup topic_tools
 * @brief A card per tool, two across, in a list that scrolls (Spectrum analyzer and Note spectrum:
 *        @ref ui_spectrum).
 * @{
 */

/** @brief What each tool's card runs when tapped. */
typedef struct {
    lv_event_cb_t spectrum;             /**< Spectrum analyzer's */
    lv_event_cb_t notes;                /**< Note spectrum's */
} tools_ui_cbs_t;

/**
 * @brief Builds the page into an empty screen. Can be called again after a theme change (the caller
 *        deletes the old screen).
 * @param[in] scr      the screen
 * @param[in] back_cb  runs on the back button
 * @param[in] cbs      runs on each tool's card
 */
void tools_ui_create(lv_obj_t *scr, lv_event_cb_t back_cb, const tools_ui_cbs_t *cbs);

/** @} */

#ifdef __cplusplus
}
#endif
