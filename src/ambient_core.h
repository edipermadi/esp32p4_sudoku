/**
 * @file ambient_core.h
 * @ingroup ambient_core
 * @brief Ambient sounds: Opus loops from the flash mixed on the speaker (Home > Sounds).
 */
#pragma once
#include <stdbool.h>
#include <stdint.h>
#include "bsp/bsp_board.h"
#include "esp_partition.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @defgroup ambient_core Sounds core
 * @ingroup topic_sounds
 * @brief Rain, wind, a fire ...: Opus loops from the flash, mixed into the speaker with the sound effects
 *        (sfx.c), each at its own volume.
 *
 * - **The sounds**: the "sounds" partition (partitions.csv), written with the firmware by the release
 *   files and the web flasher, or `make sounds`: extras/sounds.bin, made by `tools/ambient_sounds.py`
 *   from Blanket's sounds (its layout there). Mono Opus at the speaker's rate (sfx_rate()), about 4 MB;
 *   each loops sample-exact. No card needed.
 * - **Their icons**: `sounds/<key>.a8` on the card (AMBIENT_DIR), AMBIENT_ICON x AMBIENT_ICON alpha bytes
 *   (LVGL's A8), made by the same tool from Blanket's SVGs (GPL-3.0: not in the firmware); read once, at
 *   the first look (ambient_rescan()). Without them the screen shows built-in icons.
 * - **Reading them**: the partition is past 16 MiB, where flash reads pause the CPU cache and a lit
 *   panel flickers (as for the avatars' tones), so ambient_load() reads the whole image into PSRAM
 *   (4 MB, about half a second) at start-up, before the panel starts.
 * - **Decoding**: a task on core 0 (libopus, fixed point, CELT-only streams) keeps up to 1.4 s of each
 *   playing sound in a ring buffer in PSRAM, refilled 0.7 s at a time: libopus runs from flash, and in
 *   small batches the screen's drawing pushes its code out of the cache (0.2 s batches cost 3x the
 *   CPU). About 5 % of core 0 per playing sound.
 * - **Mixing**: sfx.c's mixer task calls ambient_mix() for every 10 ms it writes; each sound fades in
 *   and out (0.3 s), so tapping one on or off never clicks.
 * - **The card going away** (the USB drive, formatting, power off, a firmware update):
 *   stats_db_suspend() calls ambient_stop() first, which waits for an icon read in progress. The
 *   sounds play on (they're in the flash).
 * - Nothing here touches LVGL or sudoku.db: the screen (@ref ui_ambient) keeps the choice in the
 *   settings (store_ambient()).
 * @{
 */

#define AMBIENT_COUNT 14                                   /**< the sounds */
#define AMBIENT_DIR   BSP_SD_MOUNT_POINT "/sounds"         /**< where their icons are, on the card */
#define AMBIENT_VOL_DEFAULT 60                             /**< a sound's volume until it's moved, % */
#define AMBIENT_ICON  40                                   /**< an icon file's side, px (`AMBIENT_DIR/<key>.a8`) */
#define AMBIENT_PACK_HEADER 20                             /**< the image's header, version 2: magic, version, count, size, CRC */

/** @brief An image's header (tools/ambient_sounds.py): the "sounds" partition's, or a sounds.bin's. */
typedef struct {
    uint32_t version;                                      /**< 1 (no size, no CRC) or 2 */
    uint32_t count;                                        /**< sounds in its table */
    uint32_t header;                                       /**< the header's bytes: 12 (version 1) or 20 */
    uint32_t size;                                         /**< the image's bytes (version 2; 0: version 1) */
    uint32_t crc;                                          /**< CRC-32 of the bytes after the header (version 2) */
} ambient_pack_t;

/** @brief A sound: its key and what the screen calls it. */
typedef struct {
    const char *key;                                       /**< its name in the flash image and the settings; the icon `AMBIENT_DIR/<key>.a8` */
    const char *name;                                      /**< shown */
} ambient_sound_t;

/**
 * @brief A sound's names.
 * @param[in] i  0..AMBIENT_COUNT-1
 * @return the sound
 */
const ambient_sound_t *ambient_sound(int i);
/**
 * @brief Reads the sounds from the flash into PSRAM, checked against their CRC (version 2): at start-up, before
 *        the panel is lit, and after an install (ambient_install_core.c; the screen dark). Nothing if they're in.
 */
void ambient_load(void);
/**
 * @brief The sounds are in PSRAM, ready to play (ambient_load() found them in the flash).
 * @return true if so
 */
bool is_ambient_flashed(void);
/**
 * @brief The "sounds" partition.
 * @return it, or NULL (an older partition table: flash over USB)
 */
const esp_partition_t *ambient_partition(void);
/**
 * @brief Reads an image's header.
 * @param[in] h  its first AMBIENT_PACK_HEADER bytes
 * @param[out] out  gets what it says
 * @return false: not a sounds image this firmware reads
 */
bool ambient_pack_header(const uint8_t *h, ambient_pack_t *out);
/**
 * @brief Starts the reader task (once, at start-up, after sfx_init()).
 */
void ambient_init(void);
/**
 * @brief Looks for the icons on the card again (the screen opening): ambient_icon() follows a moment later.
 */
void ambient_rescan(void);
/**
 * @brief A sound is in the flash and can be played.
 * @param[in] i  the sound
 * @return true if so
 */
bool is_ambient_present(int i);
/**
 * @brief A sound's icon from the card, once it's been read.
 * @param[in] i  the sound
 * @return AMBIENT_ICON x AMBIENT_ICON alpha bytes (PSRAM, kept), or NULL: none
 */
const uint8_t *ambient_icon(int i);
/**
 * @brief How many of the sounds are in the flash.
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
 * @brief Pauses the mix slowly: every sound fades out over ms (the screen turning off, with a saver other
 *        than Dark). Playing again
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
 * @brief A playing sound can't be decoded (a bad flash image).
 * @param[in] i  the sound
 * @return true if so
 */
bool is_ambient_failed(int i);
/**
 * @brief The card is about to be unmounted: waits (up to 1 s) for an icon read in progress, and reads no
 *        more until the next ambient_rescan(). The mix plays on.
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
 * @brief How often a playing sound found its ring buffer empty (the decoder too slow): for checking.
 * @return how many 10 ms chunks went short since start-up
 */
uint32_t ambient_underruns(void);
/**
 * @brief How long the reader task has run (decoding, nearly all), for checking its load (devctl's `sounds`).
 * @return microseconds of CPU since start-up (FreeRTOS's run-time counter; wraps after 71 minutes)
 */
uint32_t ambient_decode_us(void);
/**
 * @brief The least stack the reader has had left, for sizing it (devctl's `sounds`).
 * @return bytes
 */
uint32_t ambient_stack_left(void);

/** @} */

#ifdef __cplusplus
}
#endif
