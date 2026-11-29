/**
 * @file avatar_store.h
 * @brief The avatars' pixels in flash: the set's emoji in the "avatars" partition (mapped), their skin-tone versions
 *        in "avatars_hi" past the first 16 MiB (read into PSRAM); installing either from the card.
 */
#pragma once
#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/** @brief The two sets of avatar pixels (each with its partition and its file on the card). */
enum {
    AV_SET_MAIN = 0,                    /**< the set's emoji: "avatars", avatars.bin */
    AV_SET_TONES,                       /**< their skin-tone versions: "avatars_hi", avatar_tones.bin */
    AV_SETS                             /**< how many */
};

/**
 * @brief At start-up, before the panel starts: maps the set's emoji if the flash holds them (else they're blank),
 *        and reads the skin-tone versions into PSRAM (a second or two; reading the flash past 16 MiB makes a lit
 *        panel flicker).
 * @return true if the set's emoji are in flash
 */
bool avatars_init(void);
/**
 * @brief The set's emoji are in flash (avatars_init() found them, or an install finished).
 * @return true if so
 */
bool is_avatars_ready(void);
/**
 * @brief The skin-tone versions are read in (their partition holds this firmware's avatar_tones.bin).
 * @return true if so
 */
bool is_avatar_tones_ready(void);
/**
 * @brief A set isn't in flash and the card has its file (this firmware's) in its root (mounted).
 * @param[in] set  AV_SET_MAIN or AV_SET_TONES
 * @return true if so
 */
bool is_avatars_installable(int set);
/**
 * @brief Then: writes the file into the set's partition in the background (a minute or so), true when started.
 *        (Writing the flash makes the panel flicker: the caller darkens the screen first.)
 * @param[in] set  AV_SET_MAIN or AV_SET_TONES
 * @return true when started
 */
bool avatars_install(int set);
/**
 * @brief The install: 0 none, 1 running (done of total bytes), 2 just finished (the avatars are there now: redraw),
 *        3 just failed. Call from the LVGL task; 2 and 3 are reported once.
 * @param[out] done   gets the bytes written (may be NULL)
 * @param[out] total  gets the bytes to write (may be NULL)
 * @return 0, 1, 2 or 3
 */
int avatars_install_poll(uint32_t *done, uint32_t *total);

#ifdef __cplusplus
}
#endif
