/**
 * @file search_core.c
 * @ingroup search_core
 * @brief The Puzzles screen's search: matching (search_core.h).
 */
#include "search_core.h"
#include <ctype.h>
#include <string.h>

/**
 * @brief Is a word (len characters) somewhere in text, ignoring case?
 * @param[in] text  where to look
 * @param[in] word  the word
 * @param[in] len   its length
 * @return true if so
 */
static bool has_word(const char *text, const char *word, size_t len)
{
    for (const char *t = text; *t; t++) {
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

/**
 * @brief A number typed ("2", "#14"): is it one of text's numbers, whole? "2" is in "Gnome 2", not in "29", "2026" or
 *        "#12"; "14" and "#14" are in "#14".
 * @param[in] text  where to look
 * @param[in] word  the number, "#" first or not
 * @param[in] len   its length
 * @return true if so
 */
static bool has_number(const char *text, const char *word, size_t len)
{
    const bool hash = word[0] == '#';
    for (const char *t = text; *t; t++) {
        if (!isdigit((unsigned char)*t) || (t > text && isdigit((unsigned char)t[-1]))) {
            continue;                               /* (a number's first digit only) */
        }
        size_t n = 0;
        while (isdigit((unsigned char)t[n])) {
            n++;
        }
        if (n == len - hash && !strncmp(t, word + hash, n) && (!hash || (t > text && t[-1] == '#'))) {
            return true;
        }
    }
    return false;
}

/**
 * @brief Is a typed word a number: digits only, "#" first or not ("2", "#14")?
 * @param[in] word  the word
 * @param[in] len   its length
 * @return true if so
 */
static bool is_number_word(const char *word, size_t len)
{
    size_t i = word[0] == '#';
    if (i == len) {
        return false;                               /* (a "#" alone) */
    }
    for (; i < len; i++) {
        if (!isdigit((unsigned char)word[i])) {
            return false;
        }
    }
    return true;
}

/* (documented in search_core.h) */
bool is_search_match(const char *query, const char *text)
{
    bool any = false;
    for (const char *q = query; *q;) {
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
        if (is_number_word(q, len) ? !has_number(text, q, len) : !has_word(text, q, len)) {
            return false;
        }
        any = true;
        q += len;
    }
    return any;
}
