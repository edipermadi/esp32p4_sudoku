/**
 * @file avatar_search_core.c
 * @ingroup avatar_search_core
 * @brief The avatar picker's search (avatar_search_core.h).
 */
#include "avatar_search_core.h"
#include <ctype.h>
#include <stddef.h>

/**
 * @brief Is it a letter, a digit or an apostrophe: part of a word?
 * @param[in] c  the character (bytes of UTF-8 beyond ASCII count as part of a word: "piñata")
 * @return true if so
 */
static bool is_word_char(unsigned char c)
{
    return isalnum(c) || c == '\'' || c >= 0x80;
}

/**
 * @brief Does a typed word (len characters) start one of the words in text, ignoring case?
 * @param[in] text  the avatar's words
 * @param[in] word  the word typed
 * @param[in] len   its length
 * @return true if so
 */
static bool starts_a_word(const char *text, const char *word, size_t len)
{
    for (const char *t = text; *t; t++) {
        if (!is_word_char((unsigned char)*t) || (t > text && is_word_char((unsigned char)t[-1]))) {
            continue;                               /* (a word's first character only) */
        }
        size_t k = 0;
        while (k < len && t[k] && tolower((unsigned char)t[k]) == tolower((unsigned char)word[k])) {
            k++;
        }
        if (k == len) {
            return true;
        }
    }
    return false;
}

/* (documented in avatar_search_core.h) */
bool is_avatar_match(const char *query, const char *words)
{
    bool any = false;
    for (const char *q = query; q && *q;) {
        while (*q == ' ') {
            q++;
        }
        size_t len = 0;
        while (q[len] && q[len] != ' ') {
            len++;
        }
        if (!len) {
            break;
        }
        if (!starts_a_word(words, q, len)) {
            return false;
        }
        any = true;
        q += len;
    }
    return any;
}

/* (documented in avatar_search_core.h) */
int avatar_search(const char *query, uint16_t *out, int max)
{
    int n = 0;
    for (int i = 0; i < AVATAR_WORD_COUNT; i++) {
        if (is_avatar_match(query, avatar_words(i))) {
            if (n < max) {
                out[n] = (uint16_t)i;
            }
            n++;
        }
    }
    return n;
}
