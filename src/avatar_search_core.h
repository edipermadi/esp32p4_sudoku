/**
 * @file avatar_search_core.h
 * @ingroup avatar_search_core
 * @brief The avatar picker's search: each avatar's words (avatar_words.c, generated) and finding the ones a search
 *        matches. Plain C, without LVGL (the PC tests build it).
 */
#pragma once
#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @defgroup avatar_search_core Avatar search core
 * @ingroup topic_players
 * @brief Finding avatars by name or keyword: "robot", "cat", "happy", "flag japan".
 * @{
 */

#define AVATAR_WORD_COUNT 1867          /**< avatars with words: AVATAR_COUNT (avatars.h; ui_avatar_picker.c checks) */

/**
 * @brief An avatar's words (tools/gen_avatar_words.py): its Unicode name, then CLDR's English keywords not in it,
 *        "robot: face, monster", "grinning face: cheerful, cheery, grin, happy, laugh, ...".
 * @param[in] i  the avatar, 0..AVATAR_WORD_COUNT-1
 * @return them ("" out of range)
 */
const char *avatar_words(int i);
/**
 * @brief Does a search match an avatar's words? Every word typed (split at spaces, any case) must start one of its
 *        words: "cat" matches "cat face" and "cats", not "duplicate"; "flag jap" matches "flag: Japan".
 * @param[in] query  what was typed
 * @param[in] words  the avatar's words (avatar_words())
 * @return true if every word typed starts one of them (false for a query without any)
 */
bool is_avatar_match(const char *query, const char *words);
/**
 * @brief The avatars a search matches, in the set's order.
 * @param[in] query  what was typed
 * @param[out] out    gets the first max of them, 0..AVATAR_WORD_COUNT-1
 * @param[in] max    out's size
 * @return how many match (may be more than max)
 */
int avatar_search(const char *query, uint16_t *out, int max);

/** @} */

#ifdef __cplusplus
}
#endif
