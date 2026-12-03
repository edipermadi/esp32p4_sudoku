/**
 * @file ambient_install_core.h
 * @ingroup ambient_install_core
 * @brief Home > Sounds' loops installed from the card: sounds.bin in its root written into the "sounds" partition.
 */
#pragma once
#include <stdbool.h>
#include <stdint.h>
#include "bsp/bsp_board.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @defgroup ambient_install_core Sounds install
 * @ingroup topic_sounds
 * @brief When the flash has no sounds (a board flashed from the IDE, after "Erase All Flash", a check that
 *        failed), `sounds.bin` in the card's root (tools/ambient_sounds.py's extras/sounds.bin, version 2: with
 *        its size and CRC) is written into the "sounds" partition, as avatars.bin is into its own: once the card
 *        is mounted, with the screen dark (writing the flash makes the panel flicker), then read into PSRAM
 *        (ambient_load()) before the screen comes back. The CRC is checked as the file is read and again on
 *        the flash; the header goes in last, so a half-written partition never counts. The file may stay on
 *        the card: it's only read while the flash has no sounds. esp32p4_sudoku.ino's installs_poll() runs it.
 * @{
 */

#define AMBIENT_PACK_FILE BSP_SD_MOUNT_POINT "/sounds.bin"   /**< the file installed */

/**
 * @brief The flash has no sounds and the card has a sounds.bin this firmware takes (that fits the partition).
 * @return true if an install can start
 */
bool is_ambient_installable(void);
/**
 * @brief Starts the install (a task on core 0). The screen must be dark (sudoku_ui_flash_dark()).
 * @return false: not installable, or no task
 */
bool ambient_install(void);
/**
 * @brief How the install is going; a finished one is reported once.
 * @param[out] done  bytes written so far (NULL: not wanted)
 * @param[out] total  bytes to write (NULL: not wanted)
 * @return 0 none, 1 running, 2 done (the sounds are in PSRAM), 3 failed
 */
int ambient_install_poll(uint32_t *done, uint32_t *total);

/** @} */

#ifdef __cplusplus
}
#endif
