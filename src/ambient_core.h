/**
 * @file ambient_core.h
 * @ingroup ambient_core
 * @brief Ambient sounds: loops from the microSD card mixed on the speaker (Home > Sounds).
 */
#pragma once
#include <stdbool.h>
#include <stdint.h>
#include "bsp/bsp_board.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @defgroup ambient_core Sounds core
 * @ingroup topic_sounds
 * @brief Rain, wind, a fire ...: looped WAV files from the card, mixed into the speaker with the sound
 *        effects (sfx.c), each at its own volume.
 *
 * - **The files**: `sounds/<key>.wav` on the card (AMBIENT_DIR), 16-bit mono PCM at the speaker's
 *   rate (sfx_rate()), made by `tools/ambient_sounds.py` from Blanket's sounds. Each one loops.
 * - **Their icons**: `sounds/<key>.a8` next to them, AMBIENT_ICON x AMBIENT_ICON alpha bytes (LVGL's A8),
 *   made by the same tool from Blanket's SVGs; read once, at the first look (ambient_rescan()).
 * - **Reading them**: a task on core 0 keeps a few seconds of each playing sound in a ring buffer in
 *   PSRAM. It opens the file for each read and closes it after (the card's FAT mount allows only 4
 *   open files, and sudoku.db holds some), about once a second a sound.
 * - **Mixing**: sfx.c's mixer task calls ambient_mix() for every 10 ms it writes; each sound fades in
 *   and out (0.3 s), so tapping one on or off never clicks.
 * - **The card going away** (the USB drive, formatting, power off, a firmware update):
 *   stats_db_suspend() calls ambient_stop() first, which stops the sounds and waits for a read in
 *   progress.
 * - Nothing here touches LVGL or sudoku.db: the screen (@ref ui_ambient) keeps the choice in the
 *   settings (store_ambient()).
 * @{
 */

#define AMBIENT_COUNT 14                                   /**< the sounds */
#define AMBIENT_DIR   BSP_SD_MOUNT_POINT "/sounds"         /**< where their files are */
#define AMBIENT_VOL_DEFAULT 60                             /**< a sound's volume until it's moved, % */
#define AMBIENT_ICON  40                                   /**< an icon file's side, px (`AMBIENT_DIR/<key>.a8`) */

/** @brief A sound: its file's name and what the screen calls it. */
typedef struct {
    const char *key;                                       /**< the file: `AMBIENT_DIR/<key>.wav`; the settings' name */
    const char *name;                                      /**< shown */
} ambient_sound_t;

/**
 * @brief A sound's names.
 * @param[in] i  0..AMBIENT_COUNT-1
 * @return the sound
 */
const ambient_sound_t *ambient_sound(int i);
/**
 * @brief Starts the reader task (once, at start-up, after sfx_init()).
 */
void ambient_init(void);
/**
 * @brief Looks for the files again (the screen opening): is_ambient_present() follows a moment later.
 */
void ambient_rescan(void);
/**
 * @brief A sound's file is on the card and can be played.
 * @param[in] i  the sound
 * @return true if so (false until the first look is done)
 */
bool is_ambient_present(int i);
/**
 * @brief A sound's icon from the card, once it's been read.
 * @param[in] i  the sound
 * @return AMBIENT_ICON x AMBIENT_ICON alpha bytes (PSRAM, kept), or NULL: none
 */
const uint8_t *ambient_icon(int i);
/**
 * @brief How many of the sounds' files are on the card.
 * @return 0..AMBIENT_COUNT
 */
int ambient_present_count(void);
/**
 * @brief A sound in the mix or out of it.
 * @param[in] i  the sound
 * @param[in] on  in the mix
 */
void ambient_set_on(int i, bool on);
/**
 * @brief A sound is in the mix.
 * @param[in] i  the sound
 * @return true if so
 */
bool is_ambient_on(int i);
/**
 * @brief A sound's volume.
 * @param[in] i  the sound
 * @param[in] percent  0..100
 */
void ambient_set_volume(int i, uint8_t percent);
/**
 * @brief A sound's volume.
 * @param[in] i  the sound
 * @return 0..100
 */
uint8_t ambient_volume(int i);
/**
 * @brief The whole mix's volume (on top of the speaker's, Settings > Sound > Volume).
 * @param[in] percent  0..100
 */
void ambient_set_master(uint8_t percent);
/**
 * @brief The whole mix's volume.
 * @return 0..100
 */
uint8_t ambient_master(void);
/**
 * @brief Plays the mix, or pauses it (fading out).
 * @param[in] on  play
 */
void ambient_play(bool on);
/**
 * @brief Pauses the mix slowly: every sound fades out over ms (the screen turning off). Playing again
 *        fades in quickly, as usual.
 * @param[in] ms  how long the fade takes
 */
void ambient_fade_out(uint32_t ms);
/**
 * @brief The mix is playing (ambient_play()).
 * @return true if so
 */
bool is_ambient_playing(void);
/**
 * @brief A playing sound has no file to read (taken off the card, or not a WAV file it can play).
 * @param[in] i  the sound
 * @return true if so
 */
bool is_ambient_failed(int i);
/**
 * @brief Stops the mix and waits (up to 1 s) for a read in progress: the card is about to be unmounted.
 */
void ambient_stop(void);
/**
 * @brief The mix as text, for the settings: "rain:60:1,wind:35:0" (key, volume, in the mix), the sounds
 *        moved from their defaults only.
 * @param[out] buf  gets it
 * @param[in] n  its size
 */
void ambient_get_text(char *buf, int n);
/**
 * @brief Sets the mix from ambient_get_text()'s text (unknown keys and bad parts are skipped).
 * @param[in] text  the text (NULL or "": the defaults)
 */
void ambient_set_text(const char *text);
/**
 * @brief Mixes the playing sounds into the speaker's samples (sfx.c's mixer task).
 * @param[in,out] acc  mono samples, -1..1, added to
 * @param[in] frames  how many
 * @return true while anything is playing or fading (the mixer keeps writing)
 */
bool ambient_mix(float *acc, int frames);
/**
 * @brief How often a playing sound found its ring buffer empty (the card too slow): for checking.
 * @return how many 10 ms chunks went short since start-up
 */
uint32_t ambient_underruns(void);

/** @} */

#ifdef __cplusplus
}
#endif
